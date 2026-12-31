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
    /// <summary>Callers who have not shown yet that they were invited. From one address no more than a home full of friends.</summary>
    private const int MostStrangers = 24, MostFromOneAddress = 5;

    /// <summary>So many calls at once may come from one guest: a new one while the old is still ending, and one to spare.</summary>
    private const int MostCallsOfAGuest = 3;

    private static readonly TimeSpan HelloTime = TimeSpan.FromSeconds(10), AskTime = TimeSpan.FromMinutes(3);

    /// <summary>
    /// So long the game server keeps somebody whose line broke. It has a copy of their progress and could change it, and it may be one that was
    /// broken into: whoever is not there any more must not stay in its hands.
    /// </summary>
    internal static readonly TimeSpan PlaceStays = TimeSpan.FromMinutes(5);

    private readonly int _places;
    private readonly QuicLinkListener _listener;
    private readonly RouterDoor _router;
    private readonly Func<IReadOnlyList<IPEndPoint>> _addresses;
    private readonly KeyFingerprint _me;
    private readonly ProfileName _myName;
    private readonly RunningFleets _fleets;
    private readonly IEntry _entry;
    private readonly ISaveStore _saves;
    private readonly KnownSaves _known;
    private readonly LauncherFolders _folders;
    private readonly TimeProvider _clock;
    private readonly ILogger _logger;

    private readonly Lock _gate = new();
    private readonly Dictionary<KeyFingerprint, Stay> _stays = [];

    /// <summary>Everybody who was ever let in, as long as we are open.</summary>
    private readonly Dictionary<KeyFingerprint, Guest> _guests = [];
    private readonly Dictionary<(SaveKey Account, IServerSession Server), Leaving> _leaving = [];
    private readonly CancellationTokenSource _stop = new();
    private readonly List<Task> _calls = [];
    private readonly List<IPAddress> _strangers = [];
    private readonly LatelyIn _latelyIn;
    private readonly Choosers _choosers;
    private readonly Dictionary<KeyFingerprint, int> _callsOf = [];
    private readonly Task _running;
    private bool _isClosing;

    public OpenDoor(ServerSize size, QuicLinkListener listener, RouterDoor router, Func<IReadOnlyList<IPEndPoint>> places, Profile host, RunningFleets fleets,
        IEntry entry, ISaveStore saves, KnownSaves known, LauncherFolders folders, TimeProvider clock, ILogger logger)
    {
        (_listener, _router, _addresses, _fleets, _entry, _saves, _known, _folders, _clock, _logger) = (listener, router, places, fleets, entry, saves, known, folders, clock, logger);
        _places = size.Guests;
        (_me, _myName) = (KeyFingerprint.Of(host.Key.PublicKey.Span), host.Name);
        (_latelyIn, _choosers) = (new LatelyIn(clock), new Choosers(clock));
        listener.IsKnown = _latelyIn.Contains;
        _entry.CodeEnded += OnCodeEnded;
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

    public IReadOnlyList<FleetInfo> Fleets
    {
        get
        {
            lock (_gate)
            {
                return [.. _fleets.Now.Select(fleet => new FleetInfo(fleet.Id, fleet.Name, _places,
                    [.. _stays.Values.Where(stay => stay.Server == fleet.Session).Select(stay => stay.Visitor.Name.Value).Order(StringComparer.OrdinalIgnoreCase)]))];
            }
        }
    }

    public IReadOnlyList<Visitor> Away
    {
        get
        {
            lock (_gate)
            {
                return [.. _guests.Where(guest => guest.Value is { MayReturn: true, Name: not null } && !_stays.ContainsKey(guest.Key))
                    .Select(guest => new Visitor(guest.Key, guest.Value.Name!, guest.Value.Picture))];
            }
        }
    }

    public IPEndPoint? Outside => _router.Outside;

    public async Task<Invitation> InviteAsync(CancellationToken cancellation)
    {
        var invitation = Invitation.Create(_addresses(), _me, _clock.GetUtcNow() + _entry.CodeLasts, _entry.HasAccounts);
        await _entry.ExpectAsync(invitation, cancellation);
        return invitation;
    }

    public bool HasCode => !_stop.IsCancellationRequested && _entry.HasCode;

    public Task SendHomeAsync(IServerSession server)
    {
        lock (_gate)
        {
            return Task.WhenAll(_stays.Values.Where(stay => stay.Server == server).Select(stay => stay.EndAsync()).ToList());
        }
    }

    public async Task<IReadOnlyList<string>> SayAsync(string text)
    {
        var missed = await Task.WhenAll(_fleets.Now.Select(async fleet =>
        {
            try
            {
                await fleet.Session.SayAsync(text);
                return null;
            }
            catch (IOException)
            {
                return fleet.Name;
            }
        }));
        return [.. missed.OfType<string>()];
    }

    public Task MuteAsync(KeyFingerprint visitor, TimeSpan? length)
    {
        lock (_gate)
        {
            return _stays.TryGetValue(visitor, out var stay) ? stay.Server.MuteAsync(stay.Account, length) : Task.CompletedTask;
        }
    }

    public async Task RemoveAsync(KeyFingerprint visitor, string? why)
    {
        _entry.Forget(visitor);
        Stay? stay;
        lock (_gate)
        {
            if (_guests.TryGetValue(visitor, out var guest))
            {
                guest.MayReturn = false;
            }
            _stays.TryGetValue(visitor, out stay);
        }
        if (stay is not null)
        {
            await stay.EndAsync(why);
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
            _isClosing = true;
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
        _entry.CodeEnded -= OnCodeEnded;
        Task[] leaving;
        lock (_gate)
        {
            leaving = [.. _leaving.Values.Select(one => one.Done)];
        }
        await Task.WhenAll(leaving);
        _stop.Dispose();
    }

    private void OnCodeEnded()
    {
        LogCodeEnded();
        Changed?.Invoke();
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
            var (isStranger, isGuest, hasSpoken) = (false, false, false);
            try
            {
                // Whoever is welcome is no stranger: they have proven their key before we get to see the call
                var isWelcome = await IsWelcomeAsync(key);
                if (isWelcome ? !TryCall(key) : !TryKnock(from))
                {
                    return;
                }
                (isStranger, isGuest) = (!isWelcome, isWelcome);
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
        var admission = await AskAsync(link, new Visitor(key, name, picture), hello);
        if (admission is not Admission.Welcome welcome)
        {
            var refused = (Admission.Refused)admission;
            LogRefused(name.Value, link.Remote, refused.Why);
            await RefuseAsync(link, wire, KindOf(refused.Why), refused);
            return;
        }

        wasInvited();
        // By the account, not only by the key: their launcher broke off and is back before we noticed, or they have just got their account
        // back, and somebody is in with the key that they lost
        List<Stay> earlier;
        lock (_gate)
        {
            earlier = [.. _stays.Where(other => other.Key == key || other.Value.Account == welcome.Account).Select(other => other.Value)];
        }
        await Task.WhenAll(earlier.Select(stay => stay.EndAsync()));
        var visitor = new Visitor(key, name, picture, hello.ShowsNewItems);
        var (stay, isClosed) = (default(Stay), false);
        using (var chooser = _choosers.TryBegin(welcome.Account, link.Remote.Address, _stop.Token))
        {
            if (chooser is null)
            {
                await RefuseAsync(link, wire, AnswerKind.Full);
                return;
            }
            var choice = new FleetChoice(wire, () => Fleets, LastOf(key));
            for (var isAgain = false; stay is null && !isClosed; isAgain = true)
            {
                if (await choice.AskAsync(isAgain, chooser.Token) is not { } fleet)
                {
                    await RefuseAsync(link, wire, Fleets.Count == 0 ? AnswerKind.NotReady : AnswerKind.Full);
                    return;
                }
                Task? before;
                do
                {
                    (stay, isClosed, before) = Enter(link, wire, visitor, welcome, fleet);
                    await (before ?? Task.CompletedTask);
                }
                while (before is not null);
            }
        }
        if (stay is null)
        {
            return;
        }
        try
        {
            // Again, now that whoever sends them away finds them here: it may have happened while we waited
            if (!await IsWelcomeAsync(key))
            {
                return;
            }
            LogIn(stay.Visitor.Name.Value, link.Remote);
            _latelyIn.Add(link.Remote.Address);
            await stay.RunAsync(hello, () => Changed?.Invoke(), _stop.Token);
        }
        finally
        {
            lock (_gate)
            {
                _stays.Remove(key);
                if (welcome.StaysHere && !stay.IsReleased && !_isClosing)
                {
                    LetGoLater(stay);
                }
            }
            stay.Dispose();
            LogOut(stay.Visitor.Name.Value);
            Changed?.Invoke();
        }
    }

    private int? LastOf(KeyFingerprint key)
    {
        lock (_gate)
        {
            return _guests.TryGetValue(key, out var guest) && _fleets.Now.Any(fleet => fleet.Id == guest.Fleet) ? guest.Fleet : null;
        }
    }

    /// <summary>Under the lock, and before anybody can come in again with this account.</summary>
    private void LetGoLater(Stay stay)
    {
        var leaving = new Leaving();
        _leaving[(stay.Account, stay.Server)] = leaving;
        leaving.Done = LetGoAsync(stay, leaving);
    }

    private async Task LetGoAsync(Stay stay, Leaving leaving)
    {
        await Task.Yield();
        var (account, server) = (stay.Account, stay.Server);
        using var over = CancellationTokenSource.CreateLinkedTokenSource(_stop.Token, leaving.IsBack.Token);
        try
        {
            while (!server.Ended.IsCompleted)
            {
                await Task.WhenAny(server.Ended, Task.Delay(PlaceStays, _clock, over.Token));
                lock (_gate)
                {
                    if (over.IsCancellationRequested)
                    {
                        return;
                    }
                    leaving.HasBegun = true;
                }
                if (await server.ReleaseAsync(account, _stop.Token))
                {
                    return;
                }
                LogStillThere(stay.Visitor.Name.Value);
                lock (_gate)
                {
                    leaving.HasBegun = false;  // They can come back meanwhile. Else once more later
                }
            }
        }
        catch (OperationCanceledException)
        {
            // We close, and then the game server lets go of everybody
        }
        finally
        {
            lock (_gate)
            {
                if (_leaving.GetValueOrDefault((account, server)) == leaving)
                {
                    _leaving.Remove((account, server));
                }
            }
            leaving.IsBack.Dispose();
        }
    }

    /// <returns>Null if the fleet is full or gone. And whether there is no use in asking for another: we may have closed while they chose, or they called twice at once.
    /// And what to wait for before it is tried again: the fleet lets go of them at this moment, from before.</returns>
    private (Stay? Stay, bool IsClosed, Task? Before) Enter(QuicLink link, Wire wire, Visitor visitor, Admission.Welcome welcome, int id)
    {
        lock (_gate)
        {
            if (_isClosing || _stays.ContainsKey(visitor.Key) || _stays.Values.Any(other => other.Account == welcome.Account))
            {
                return (null, true, null);
            }
            if (_fleets.Now.FirstOrDefault(one => one.Id == id) is not { } fleet || _stays.Values.Count(other => other.Server == fleet.Session) >= _places)
            {
                return (null, false, null);
            }
            if (_leaving.TryGetValue((welcome.Account, fleet.Session), out var leaving))
            {
                if (leaving.HasBegun)
                {
                    return (null, false, leaving.Done);
                }
                leaving.IsBack.Cancel();
                _leaving.Remove((welcome.Account, fleet.Session));
            }
            if (!_guests.TryGetValue(visitor.Key, out var guest))
            {
                _guests.Add(visitor.Key, guest = new Guest(AddressOf(_guests.Count)));
            }
            (guest.Name, guest.Picture, guest.MayReturn, guest.Fleet) = (welcome.Name ?? FreeName(visitor.Key, visitor.Name), visitor.Picture, true, id);
            var stay = new Stay(link, wire, visitor with { Name = guest.Name }, welcome, guest.Address, _entry, fleet.Session, _saves, _known, _folders, _clock, _logger);
            _stays.Add(visitor.Key, stay);
            return (stay, false, null);
        }
    }

    private async Task RefuseAsync(QuicLink link, Wire wire, AnswerKind reason, Admission.Refused? why = null)
    {
        await wire.SendAsync(new Answer(reason, Text: why?.Text, Until: why?.Until), _stop.Token);
        await Task.WhenAny(link.Closed, Task.Delay(TimeSpan.FromSeconds(2), _stop.Token));  // They hang up once they have read it
    }

    private static AnswerKind KindOf(Refusal why) => why switch
    {
        Refusal.OldCode => AnswerKind.OldCode,
        Refusal.Full => AnswerKind.Full,
        Refusal.NotOnList => AnswerKind.NotOnList,
        Refusal.Banned => AnswerKind.Banned,
        Refusal.SentAway => AnswerKind.SentAway,
        Refusal.NameTaken => AnswerKind.NameTaken,
        Refusal.TooManyNew => AnswerKind.TooManyNew,
        Refusal.TooManyNewHere => AnswerKind.TooManyNewHere,
        Refusal.WrongRecoveryCode => AnswerKind.WrongRecoveryCode,
        Refusal.HasAccount => AnswerKind.HasAccount,
        Refusal.NotAFriend => AnswerKind.NotAFriend,
        _ => AnswerKind.No,
    };

    private Task<bool> IsWelcomeAsync(KeyFingerprint key) => _entry.IsWelcomeAsync(key, _stop.Token);

    /// <summary>Two of the same name could not be told apart in the game, and it invites by name. Whoever has had one keeps it.</summary>
    private ProfileName FreeName(KeyFingerprint key, ProfileName name)
    {
        var all = Enumerable.Range(2, 10_000).Select(name.WithNumber).Prepend(name);
        if (_guests[key].Name is { } had && all.Contains(had))
        {
            return had;
        }
        var taken = _guests.Where(other => other.Key != key).Select(other => other.Value.Name).Append(_myName).ToHashSet();
        return all.First(one => !taken.Contains(one));
    }

    private async Task<Admission> AskAsync(QuicLink link, Visitor visitor, Hello hello)
    {
        lock (_gate)
        {
            if (_isClosing)
            {
                return new Admission.Refused(Refusal.No);
            }
            // With several fleets they see for themselves which one is full
            if (_fleets.Now is [var only] && !_stays.ContainsKey(visitor.Key) && _stays.Values.Count(stay => stay.Server == only.Session) >= _places)
            {
                return new Admission.Refused(Refusal.Full);  // Before anybody is asked: a code stays good for when there is room
            }
        }
        var recovery = hello.Recovery?.Check(_me, visitor.Key);
        if (hello.Recovery is not null && recovery is null)
        {
            return new Admission.Refused(Refusal.WrongRecoveryCode);
        }
        var caller = new Caller(visitor, hello.Secret ?? [], recovery, link.Remote.Address) { Places = FriendDoor.PlacesOf(link.Remote.Address, hello.Places) };
        using var time = CancellationTokenSource.CreateLinkedTokenSource(_stop.Token);
        time.CancelAfter(AskTime);
        var asking = _entry.AskAsync(caller, time.Token);
        if (await Task.WhenAny(asking, link.Closed) != asking)
        {
            await time.CancelAsync();  // They did not wait
        }
        try
        {
            return await asking;
        }
        catch (OperationCanceledException)
        {
            return new Admission.Refused(Refusal.No);
        }
    }

    /// <summary>127.0.0.2 and up. All of 127.x.x.x is this computer, so there is one for sixteen million.</summary>
    private static IPAddress AddressOf(int guest)
    {
        var number = 0x7F00_0002 + guest;
        return new IPAddress([(byte)(number >> 24), (byte)(number >> 16), (byte)(number >> 8), (byte)number]);
    }

    [LoggerMessage(LogLevel.Warning, "The game server did not let go of {Name}, whose line broke. It is tried again")]
    private partial void LogStillThere(string name);

    [LoggerMessage(LogLevel.Information, "{Name} is in, from {Remote}")]
    private partial void LogIn(string name, IPEndPoint remote);

    [LoggerMessage(LogLevel.Information, "{Name} is gone")]
    private partial void LogOut(string name);

    [LoggerMessage(LogLevel.Information, "{Name} from {Remote} was not let in: {Reason}")]
    private partial void LogRefused(string name, IPEndPoint remote, Refusal reason);

    [LoggerMessage(LogLevel.Information, "The code has ended, because several callers in a row were refused")]
    private partial void LogCodeEnded();

    [LoggerMessage(LogLevel.Error, "A call from {Remote} broke")]
    private partial void LogBroken(Exception fault, IPEndPoint remote);

    [LoggerMessage(LogLevel.Information, "A call from {Remote} ended: {Reason}")]
    private partial void LogEnded(IPEndPoint remote, string reason);

    /// <summary>Somebody whose line broke, and whom the game server still has.</summary>
    private sealed class Leaving
    {
        public CancellationTokenSource IsBack { get; } = new();

        public bool HasBegun { get; set; }

        public Task Done { get; set; } = Task.CompletedTask;
    }

    /// <summary>
    /// What stays the same for one guest however often they go and come. The server knows them in a level by name and address, and keeps
    /// their place there when their line breaks: if the next guest got the same address, they could take it.
    /// </summary>
    private sealed class Guest(IPAddress address)
    {
        public IPAddress Address { get; } = address;

        /// <summary>Null until they are really in for the first time.</summary>
        public ProfileName? Name { get; set; }

        public ProfilePicture? Picture { get; set; }

        public bool MayReturn { get; set; }

        /// <summary>Where they were last.</summary>
        public int Fleet { get; set; }
    }
}
