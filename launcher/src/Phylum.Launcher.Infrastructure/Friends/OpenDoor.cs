using System.Net;
using System.Threading.Channels;
using Microsoft.Extensions.Logging;
using Phylum.Launcher.Application.Friends;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Domain.Friends;
using Phylum.Launcher.Domain.Profiles;
using Phylum.Launcher.Quic;

namespace Phylum.Launcher.Infrastructure.Friends;

/// <summary>The host's side: takes calls, asks the host about each new friend, and looks after those who are in.</summary>
internal sealed partial class OpenDoor : IOpenDoor
{
    /// <summary>A party has four places, and one is the host's.</summary>
    private const int MostVisitors = 3;

    /// <summary>Callers who have not shown yet that they were invited. From one address no more than a home full of friends.</summary>
    private const int MostStrangers = 24, MostFromOneAddress = 5;

    /// <summary>So many calls at once may come from one guest: a new one while the old is still ending, and one to spare.</summary>
    private const int MostCallsOfAGuest = 3;

    /// <summary>Questions to the host at a time, and refusals in a row until the code ends: a new key costs a stranger nothing.</summary>
    private const int MostQuestions = 3, MostRefusals = 3;

    /// <summary>Longer than a door stays open, and it dies with the door.</summary>
    private static readonly TimeSpan CodeLasts = TimeSpan.FromDays(30), HelloTime = TimeSpan.FromSeconds(10), AskTime = TimeSpan.FromMinutes(3);

    private readonly QuicLinkListener _listener;
    private readonly RouterDoor _router;
    private readonly Func<IReadOnlyList<IPEndPoint>> _places;
    private readonly KeyFingerprint _me;
    private readonly Profile _host;
    private readonly IServerSession _server;
    private readonly Func<Visitor, CancellationToken, Task<HostAnswer>> _ask;
    private readonly ISaveStore _saves;
    private readonly FriendService _friends;
    private readonly KnownSaves _known;
    private readonly LauncherFolders _folders;
    private readonly TimeProvider _clock;
    private readonly ILogger _logger;

    private readonly Lock _gate = new();
    private Invitation? _invitation;
    private int _refusals;

    /// <summary>Whom the host does not want to be asked about again, and whom they are asked about right now.</summary>
    private readonly HashSet<KeyFingerprint> _refused = [], _asking = [];
    private readonly Dictionary<KeyFingerprint, Stay> _stays = [];

    /// <summary>Everybody who was ever let in, as long as we are open.</summary>
    private readonly Dictionary<KeyFingerprint, Guest> _guests = [];
    private readonly CancellationTokenSource _stop = new();
    private readonly List<Task> _calls = [];
    private readonly List<IPAddress> _strangers = [];
    private readonly Dictionary<KeyFingerprint, int> _callsOf = [];
    private readonly Task _running;

    public OpenDoor(QuicLinkListener listener, RouterDoor router, Func<IReadOnlyList<IPEndPoint>> places, Profile host, IServerSession server,
        Func<Visitor, CancellationToken, Task<HostAnswer>> ask, ISaveStore saves, FriendService friends, KnownSaves known, LauncherFolders folders, TimeProvider clock, ILogger logger)
    {
        (_listener, _router, _places, _server, _ask, _saves, _friends, _known, _folders, _clock, _logger) = (listener, router, places, server, ask, saves, friends, known, folders, clock, logger);
        (_me, _host) = (KeyFingerprint.Of(host.Key.PublicKey.Span), host);
        _running = TakeCallsAsync();
    }

    public event Action? Changed;

    public RouterAnswer Router => _router.Answer;

    public int Port => _listener.Port;

    public IReadOnlyList<Visitor> Visitors
    {
        get
        {
            lock (_gate)
            {
                return [.. _stays.Values.Select(stay => stay.Visitor)];
            }
        }
    }

    public Invitation Invite()
    {
        var invitation = Invitation.Create(_places(), _me, _clock.GetUtcNow() + CodeLasts);
        lock (_gate)
        {
            (_invitation, _refusals) = (invitation, 0);
            _refused.Clear();  // It may have been a mistake
        }
        return invitation;
    }

    public bool HasCode
    {
        get
        {
            lock (_gate)
            {
                return _invitation is not null;
            }
        }
    }

    public async Task RemoveAsync(KeyFingerprint visitor)
    {
        Stay? stay;
        lock (_gate)
        {
            _refused.Add(visitor);
            if (_guests.TryGetValue(visitor, out var guest))
            {
                guest.MayReturn = false;
            }
            _stays.TryGetValue(visitor, out stay);
        }
        if (stay is not null)
        {
            await stay.EndAsync();
        }
    }

    public async ValueTask DisposeAsync()
    {
        if (_stop.IsCancellationRequested)
        {
            return;
        }
        Stay[] stays;
        lock (_gate)
        {
            _invitation = null;
            foreach (var guest in _guests.Values)
            {
                guest.MayReturn = false;
            }
            stays = [.. _stays.Values];
        }
        // First everybody gets their progress, then the door closes
        try
        {
            await Task.WhenAll(stays.Select(stay => stay.EndAsync()));
        }
        finally
        {
            await _stop.CancelAsync();
            await _listener.DisposeAsync();
            await _router.DisposeAsync();
        }
        await _running;
        _stop.Dispose();
    }

    private async Task TakeCallsAsync()
    {
        try
        {
            while (true)
            {
                var link = await _listener.AcceptAsync(_stop.Token);
                _calls.RemoveAll(call => call.IsCompleted);
                _calls.Add(AnswerAsync(link));
            }
        }
        catch (Exception fault) when (fault is OperationCanceledException or ChannelClosedException)
        {
            await Task.WhenAll(_calls);
        }
    }

    /// <summary>Whoever may return is none: they have proven their key before we get to see the call.</summary>
    private bool IsStranger(QuicLink link)
    {
        lock (_gate)
        {
            return !MayReturn(KeyFingerprint.Of(link.PeerKey));
        }
    }

    private bool TryKnock(IPAddress from)
    {
        lock (_gate)
        {
            if (_strangers.Count >= MostStrangers || _strangers.Count(from.Equals) >= MostFromOneAddress)
            {
                return false;
            }
            _strangers.Add(from);
            return true;
        }
    }

    private bool TryCall(KeyFingerprint guest)
    {
        lock (_gate)
        {
            var calls = _callsOf.GetValueOrDefault(guest);
            if (calls >= MostCallsOfAGuest)
            {
                return false;
            }
            _callsOf[guest] = calls + 1;
            return true;
        }
    }

    private void EndCall(KeyFingerprint guest)
    {
        lock (_gate)
        {
            if (--_callsOf[guest] == 0)
            {
                _callsOf.Remove(guest);
            }
        }
    }

    private async Task AnswerAsync(QuicLink link)
    {
        var from = link.Remote.Address;
        await using (link)
        {
            var key = KeyFingerprint.Of(link.PeerKey);
            var isStranger = IsStranger(link);
            if (isStranger ? !TryKnock(from) : !TryCall(key))
            {
                return;
            }
            var isGuest = !isStranger;
            var hasSpoken = false;
            try
            {
                using var time = CancellationTokenSource.CreateLinkedTokenSource(_stop.Token);
                time.CancelAfter(HelloTime);
                await using var stream = await link.AcceptStreamAsync(time.Token);
                hasSpoken = true;
                using var wire = new Wire(stream);
                var hello = await wire.ReceiveHelloAsync(time.Token);
                await LetInAsync(link, wire, hello, NoStranger);
            }
            catch (Exception fault) when (fault is IOException or OperationCanceledException or ChannelClosedException or ObjectDisposedException)
            {
                if (hasSpoken)  // Else they only looked whether we are open
                {
                    LogEnded(link.Remote, fault.Message);
                }
            }
#pragma warning disable CA1031  // One call must never take the door and the others with it, whatever is wrong with it
            catch (Exception fault)
            {
                LogBroken(fault, link.Remote);
            }
#pragma warning restore CA1031
            finally
            {
                NoStranger();
                if (isGuest)
                {
                    EndCall(key);
                }
            }

            void NoStranger()
            {
                lock (_gate)
                {
                    if (isStranger)
                    {
                        isStranger = false;
                        _strangers.Remove(from);
                    }
                }
            }
        }
    }

    private async Task LetInAsync(QuicLink link, Wire wire, Hello hello, Action wasInvited)
    {
        var key = KeyFingerprint.Of(link.PeerKey);
        if (hello.Version != Wire.Version)
        {
            await RefuseAsync(link, wire, AnswerKind.OtherVersion);
            return;
        }
        if (!ProfileName.TryCreate(hello.Name, out var name) || key == _me)
        {
            await RefuseAsync(link, wire, AnswerKind.No);
            return;
        }
        var picture = ProfilePicture.TryCreate(hello.Picture, out var known) ? known : null;
        var refusal = await CheckAsync(link, new Visitor(key, name, picture), hello);
        if (refusal is { } reason)
        {
            LogRefused(name.Value, link.Remote, reason);
            await RefuseAsync(link, wire, reason);
            return;
        }

        wasInvited();
        var isFriend = await _friends.IsFriendAsync(_host.Id, key, _stop.Token);
        if (isFriend)
        {
            await _friends.RememberAsync(_host.Id, new FriendEntry(key, name, picture, FriendDoor.PlacesOf(link.Remote.Address, hello.Places)), _stop.Token);  // They may have moved
        }
        Stay? earlier;
        lock (_gate)
        {
            _stays.TryGetValue(key, out earlier);
        }
        if (earlier is not null)
        {
            await earlier.EndAsync();  // Their launcher broke off and is back before we noticed
        }
        Stay stay;
        lock (_gate)
        {
            // Again: the host may have sent them away while we waited, or closed, or they called twice at once
            if (!MayReturn(key) || _stays.ContainsKey(key))
            {
                return;
            }
            if (_stays.Count >= MostVisitors)
            {
                stay = null!;
            }
            else
            {
                var guest = _guests[key];
                guest.Name = FreeName(key, name);
                stay = new Stay(link, wire, new Visitor(key, guest.Name, picture), guest.Address, _server, _saves, _known, _folders, _logger);
                _stays.Add(key, stay);
            }
        }
        if (stay is null)
        {
            await RefuseAsync(link, wire, AnswerKind.Full);
            return;
        }
        LogIn(stay.Visitor.Name.Value, link.Remote);
        try
        {
            await stay.RunAsync(hello, isFriend ? _host : null, () => Changed?.Invoke(), _stop.Token);
        }
        finally
        {
            lock (_gate)
            {
                _stays.Remove(key);
            }
            stay.Dispose();
            LogOut(stay.Visitor.Name.Value);
            Changed?.Invoke();
        }
    }

    private async Task RefuseAsync(QuicLink link, Wire wire, AnswerKind reason)
    {
        await wire.SendAsync(new Answer(reason), _stop.Token);
        await Task.WhenAny(link.Closed, Task.Delay(TimeSpan.FromSeconds(2), _stop.Token));  // They hang up once they have read it
    }

    private bool MayReturn(KeyFingerprint key) => _guests.TryGetValue(key, out var guest) && guest.MayReturn;

    /// <summary>Two of the same name could not be told apart in the game, and it invites by name. Whoever has had one keeps it.</summary>
    private ProfileName FreeName(KeyFingerprint key, ProfileName name)
    {
        var all = Enumerable.Range(2, 10_000).Select(name.WithNumber).Prepend(name);
        if (_guests[key].Name is { } had && all.Contains(had))
        {
            return had;
        }
        var taken = _guests.Where(other => other.Key != key).Select(other => other.Value.Name).Append(_host.Name).ToHashSet();
        return all.First(one => !taken.Contains(one));
    }

    /// <returns>Why not, or null.</returns>
    private async Task<AnswerKind?> CheckAsync(QuicLink link, Visitor visitor, Hello hello)
    {
        var isFriend = await _friends.IsFriendAsync(_host.Id, visitor.Key, _stop.Token);
        var wasHere = isFriend || _known.Knows(visitor.Key);
        lock (_gate)
        {
            if (!isFriend && _guests.TryGetValue(visitor.Key, out var before) && before.CameAsFriend)
            {
                (before.MayReturn, before.CameAsFriend) = (false, false);  // Removed from the list since then
            }
            if (MayReturn(visitor.Key))
            {
                return null;
            }
            if (_stays.Count >= MostVisitors)
            {
                return AnswerKind.Full;  // The code stays good for when there is room
            }
            var hasCode = _invitation is { } invitation && invitation.Expires > _clock.GetUtcNow() && invitation.HasSecret(hello.Secret ?? []);
            if (!hasCode && !isFriend)
            {
                return hello.Secret is { Length: > 0 } ? AnswerKind.OldCode : AnswerKind.NotAFriend;  // None arrives as an empty one
            }
            if (_refused.Contains(visitor.Key))  // A friend as well, if they were sent away
            {
                return AnswerKind.No;
            }
            // Strangers must not take up all questions while a friend waits
            if (_asking.Count >= MostQuestions && !wasHere)
            {
                return AnswerKind.Full;
            }
            if (!_asking.Add(visitor.Key))
            {
                return AnswerKind.No;  // They called twice, and the host sees the first
            }
        }
        try
        {
            return await AskAsync(link, visitor with { Past = isFriend ? VisitorPast.Friend : await PastOfAsync(visitor, wasHere) }, hello);
        }
        finally
        {
            lock (_gate)
            {
                _asking.Remove(visitor.Key);
            }
        }
    }

    private async Task<VisitorPast> PastOfAsync(Visitor visitor, bool wasHere) =>
        wasHere ? VisitorPast.WasHere
        : (await _saves.ListAsync(_stop.Token)).Any(save => save.Key.IsFriends && string.Equals(save.PlayerName, visitor.Name.Value, StringComparison.OrdinalIgnoreCase)) ? VisitorPast.OnlyTheName
        : VisitorPast.None;

    /// <returns>Why not, or null.</returns>
    private async Task<AnswerKind?> AskAsync(QuicLink link, Visitor visitor, Hello hello)
    {
        using var time = CancellationTokenSource.CreateLinkedTokenSource(_stop.Token);
        time.CancelAfter(AskTime);
        var asking = _ask(visitor, time.Token);
        if (await Task.WhenAny(asking, link.Closed) != asking)
        {
            await time.CancelAsync();
            return AnswerKind.No;  // They did not wait
        }
        HostAnswer answer;
        try
        {
            answer = await asking;
            if (answer == HostAnswer.Refuse)
            {
                // A friend may ask again, and says nothing about the code. If the time is over, the host has said nothing at all
                if (visitor.Past != VisitorPast.Friend && !time.IsCancellationRequested)
                {
                    Refuse(visitor.Key);
                }
                return AnswerKind.No;
            }
        }
        catch (OperationCanceledException)
        {
            return AnswerKind.No;
        }
        if (answer == HostAnswer.AddFriend)
        {
            await _friends.RememberAsync(_host.Id, new FriendEntry(visitor.Key, visitor.Name, visitor.Picture, FriendDoor.PlacesOf(link.Remote.Address, hello.Places)), _stop.Token);
        }
        lock (_gate)
        {
            if (!_guests.TryGetValue(visitor.Key, out var guest))
            {
                _guests.Add(visitor.Key, guest = new Guest(AddressOf(_guests.Count)));
            }
            guest.MayReturn = true;
            guest.CameAsFriend = answer == HostAnswer.AddFriend || visitor.Past == VisitorPast.Friend;
            _refusals = 0;
        }
        return null;
    }

    private void Refuse(KeyFingerprint visitor)
    {
        lock (_gate)
        {
            _refused.Add(visitor);
            if (++_refusals < MostRefusals || _invitation is null)
            {
                return;
            }
            _invitation = null;
        }
        LogCodeEnded();
        Changed?.Invoke();
    }

    /// <summary>127.0.0.2 and up. All of 127.x.x.x is this computer, so there is one for sixteen million.</summary>
    private static IPAddress AddressOf(int guest)
    {
        var number = 0x7F00_0002 + guest;
        return new IPAddress([(byte)(number >> 24), (byte)(number >> 16), (byte)(number >> 8), (byte)number]);
    }

    [LoggerMessage(LogLevel.Information, "{Name} is in, from {Remote}")]
    private partial void LogIn(string name, IPEndPoint remote);

    [LoggerMessage(LogLevel.Information, "{Name} is gone")]
    private partial void LogOut(string name);

    [LoggerMessage(LogLevel.Information, "{Name} from {Remote} was not let in: {Reason}")]
    private partial void LogRefused(string name, IPEndPoint remote, AnswerKind reason);

    [LoggerMessage(LogLevel.Information, "The code has ended, because several callers in a row were refused")]
    private partial void LogCodeEnded();

    [LoggerMessage(LogLevel.Error, "A call from {Remote} broke")]
    private partial void LogBroken(Exception fault, IPEndPoint remote);

    [LoggerMessage(LogLevel.Information, "A call from {Remote} ended: {Reason}")]
    private partial void LogEnded(IPEndPoint remote, string reason);

    /// <summary>
    /// What stays the same for one guest however often they go and come. The server knows them in a level by name and address, and keeps
    /// their place there when their line breaks: if the next guest got the same address, they could take it.
    /// </summary>
    private sealed class Guest(IPAddress address)
    {
        public IPAddress Address { get; } = address;

        /// <summary>Null until they are really in for the first time.</summary>
        public ProfileName? Name { get; set; }

        public bool MayReturn { get; set; }

        /// <summary>Then they may return only as long as they are one.</summary>
        public bool CameAsFriend { get; set; }
    }
}
