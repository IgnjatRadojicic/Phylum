using System.Net;
using Microsoft.Extensions.Logging;
using Phylum.Launcher.Application.Common;
using Phylum.Launcher.Application.Friends;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Domain.Friends;
using Phylum.Launcher.Domain.Profiles;
using Phylum.Launcher.Infrastructure.Playing;
using Phylum.Launcher.Quic;

namespace Phylum.Launcher.Infrastructure.Friends;

/// <summary>The friend's side, until they are in. From then on it is <see cref="Visit"/>.</summary>
internal sealed partial class FriendVisit(LauncherFolders folders, SavesLock savesLock, LeftoverServers leftovers, ISaveStore saves, FriendService friends, ILogger<FriendVisit> logger) : IFriendVisit
{
    /// <summary>For one message to the host, on a slow line too.</summary>
    internal TimeSpan SendTime { get; init; } = TimeSpan.FromMinutes(2);

    private static readonly TimeSpan ConnectTime = TimeSpan.FromSeconds(12), LookTime = TimeSpan.FromSeconds(6), NextPlaceAfter = TimeSpan.FromMilliseconds(700), AnswerTime = TimeSpan.FromMinutes(4);

    /// <summary>Another one only in tests, where both ends are on one computer.</summary>
    internal int LevelPort { get; init; } = Stay.LevelPort;

    public async Task<Result<IVisit, JoinError>> StartAsync(Profile profile, JoinRequest request, IProgress<JoinStage> progress, CancellationToken cancellation)
    {
        var (host, places) = request.Invitation is { } invitation ? (invitation.Host, invitation.Places)
            : request.Friend is { } friend ? (friend.Key, friend.Places) : throw new ArgumentException("Where to?", nameof(request));
        // Our own server must not run meanwhile: it would write to the same progress, and has the ports that the game wants
        if (savesLock.TryTake() is not { } alone)
        {
            return JoinError.AlreadyPlaying;
        }
        QuicLink? link = null;
        Visit? visit = null;
        try
        {
            progress.Report(JoinStage.Connecting);
            // One that a crashed launcher left would write our progress of before over what we win now
            await leftovers.CloseAsync(cancellation);
            try
            {
                link = await ConnectAsync(new PeerIdentity(profile.Key.ToArray()), host, places, ConnectTime, cancellation);
            }
            catch (Exception fault) when (fault is not OperationCanceledException)  // The library is missing, or not for this computer
            {
                LogNoLibrary(fault);
                return JoinError.NoEncryption;
            }
            if (link is null)
            {
                return JoinError.NotReached;
            }
            var stream = await link.OpenStreamAsync(cancellation);
            var wire = new Wire(stream);
            var ours = await ReadOursAsync(profile.Save, cancellation);
            var isRestored = await new Restored(folders).IsNewsForAsync(profile.Save, host, cancellation);
            var last = isRestored ? null : await new LastVisit(folders).FindAsync(profile.Id, host, ours, cancellation);
            await wire.SendAsync(new Hello(Wire.Version, profile.Name.Value, profile.Picture?.Number, request.Invitation?.Secret.ToArray(), isRestored ? null : KnownSaves.HashOf(ours), last,
                Wire.Pack(ours is null ? [] : saves.LooksOf(ours).Where(saves.HasLook)), [.. FriendDoor.OwnPlaces().Take(Invitation.MostPlaces).Select(place => place.ToString())]), cancellation);
            progress.Report(JoinStage.WaitingForHost);
            using var time = CancellationTokenSource.CreateLinkedTokenSource(cancellation);
            time.CancelAfter(AnswerTime);
            var answer = await wire.ReceiveAnswerAsync(time.Token);
            if (answer.Kind == AnswerKind.NotAFriend)
            {
                await friends.RemoveAsync(profile.Id, host, cancellation);
            }
            if (answer.Kind != AnswerKind.Welcome)
            {
                return answer.Kind switch
                {
                    AnswerKind.OldCode => JoinError.OldCode,
                    AnswerKind.Full => JoinError.Full,
                    AnswerKind.NotAFriend => JoinError.NotAFriend,
                    AnswerKind.OtherVersion => JoinError.OtherVersion,
                    _ => JoinError.HostSaidNo,
                };
            }
            if (!SaveKey.TryCreate(answer.Account, out var account) || answer.Connections is not { Count: > 0 and <= 16 } connections
                || connections.Append(answer.Quality).Append(answer.Web).Append(answer.Redirector).Any(port => port is <= 0 or > ushort.MaxValue))
            {
                return JoinError.OtherVersion;
            }
            if (answer.IsFriend && ProfileName.TryCreate(answer.HostName, out var name))
            {
                await friends.RememberAsync(profile.Id, new FriendEntry(host, name, ProfilePicture.TryCreate(answer.HostPicture, out var picture) ? picture : null, [link.Remote, .. places]), cancellation);
            }
            else
            {
                await friends.RemoveAsync(profile.Id, host, cancellation);  // We came with a code, because they had removed us
            }
            progress.Report(JoinStage.SendingHeroes);
            if (answer.NeedsSave)
            {
                await SendOursAsync(link, wire, ours, Wire.Unpack(answer.Looks), cancellation);
            }
            var ports = new ServerPorts(answer.Web, answer.Redirector) { Connections = [.. connections.Distinct()], Quality = answer.Quality };
            if (await GuestRelay.OpenAsync(link, ports, LevelPort) is not { } relay)
            {
                return JoinError.AlreadyPlaying;
            }
            visit = new Visit(link, stream, wire, relay, account, profile, host, saves, folders, alone, isRestored, logger);
            return visit;
        }
        catch (Exception fault) when (fault is IOException || fault is OperationCanceledException && !cancellation.IsCancellationRequested)
        {
            LogBroken(fault);
            return JoinError.ConnectionLost;
        }
        finally
        {
            if (visit is null)
            {
                if (link is not null)
                {
                    await link.DisposeAsync();
                }
                alone.Dispose();
            }
        }
    }

    public async Task<bool> IsOpenAsync(Profile profile, FriendEntry host, CancellationToken cancellation)
    {
        try
        {
            // Only they have the key, so it is enough that somebody answers. We hang up before we have said a word
            var link = await ConnectAsync(new PeerIdentity(profile.Key.ToArray()), host.Key, host.Places, LookTime, cancellation, isQuiet: true);
            if (link is null)
            {
                return false;
            }
            await link.DisposeAsync();
            return true;
        }
#pragma warning disable CA1031  // The library is missing: joining says so, and looking every half a minute must not
        catch (Exception fault) when (fault is not OperationCanceledException)
        {
            return false;
        }
#pragma warning restore CA1031
    }

    private async Task<byte[]?> ReadOursAsync(SaveKey save, CancellationToken cancellation)
    {
        var ours = await saves.ReadAsync(save, cancellation);
        if (ours is null || await saves.NumberLooksAsync(ours, cancellation) is var numbered && ReferenceEquals(numbered, ours))
        {
            return ours;
        }
        await saves.WriteAsync(save, numbered, cancellation);  // Else it would be another save at each visit than the one here
        return await saves.ReadAsync(save, cancellation);
    }

    /// <summary>First the looks that the host does not have. If it stops reading, we do not wait for ever.</summary>
    private async Task SendOursAsync(QuicLink link, Wire wire, byte[]? ours, IReadOnlyList<HeroLookId> wanted, CancellationToken cancellation)
    {
        var has = ours is null ? [] : saves.LooksOf(ours);
        foreach (var id in wanted.Where(has.Contains))
        {
            if (await saves.ReadLookAsync(id, cancellation) is { } look)
            {
                await WithinAsync(token => wire.SendAsync(look, token));
            }
        }
        await WithinAsync(token => wire.SendAsync(MessageKind.Save, ours ?? [], token));

        async Task WithinAsync(Func<CancellationToken, Task> send)
        {
            using var time = CancellationTokenSource.CreateLinkedTokenSource(cancellation);
            time.CancelAfter(SendTime);
            using var closing = time.Token.Register(link.Close);  // What is on its way cannot be called back in another way
            await send(time.Token);
        }
    }

    /// <summary>
    /// Tries the places one after the other, but does not wait for one to fail. The first that answers is it.
    /// Throws only if none could even be tried: then it is not the places but the library.
    /// </summary>
    private async Task<QuicLink?> ConnectAsync(PeerIdentity identity, KeyFingerprint expected, IReadOnlyList<IPEndPoint> places, TimeSpan longest, CancellationToken cancellation, bool isQuiet = false)
    {
        using var enough = CancellationTokenSource.CreateLinkedTokenSource(cancellation);
        enough.CancelAfter(longest);
        var host = expected.Value.ToArray();
        var tries = new List<Task<QuicLink?>>();
        var faults = new List<Exception>();
        var isFound = false;
        for (var i = 0; i < places.Count; ++i)
        {
            tries.Add(TryAsync(places[i], i * NextPlaceAfter));
        }
        QuicLink? found = null;
        while (tries.Count > 0)
        {
            var done = await Task.WhenAny(tries);
            tries.Remove(done);
            var link = await done;
            if (found is null && link is not null)
            {
                (found, isFound) = (link, true);
                await enough.CancelAsync();
            }
            else if (link is not null)
            {
                await link.DisposeAsync();
            }
        }
        cancellation.ThrowIfCancellationRequested();
        return found is null && places.Count > 0 && faults.Count == places.Count ? throw new AggregateException(faults) : found;

        async Task<QuicLink?> TryAsync(IPEndPoint place, TimeSpan after)
        {
            try
            {
                await Task.Delay(after, enough.Token);
                var link = await QuicLink.ConnectAsync(identity, place, host, enough.Token, (why, status) =>
                {
                    if (!isFound && !isQuiet)
                    {
                        LogNotThere(place, why, status);
                    }
                });
                if (link is not null && !isQuiet)
                {
                    LogThere(place);
                }
                return link;
            }
            catch (OperationCanceledException)
            {
                return null;
            }
#pragma warning disable CA1031  // A place that cannot even be tried must not spoil the others
            catch (Exception fault)
            {
                lock (faults)
                {
                    faults.Add(fault);
                }
                if (!isQuiet)
                {
                    LogCannotTry(fault, place);
                }
                return null;
            }
#pragma warning restore CA1031
        }
    }

    [LoggerMessage(LogLevel.Information, "The host was reached at {Place}")]
    private partial void LogThere(IPEndPoint place);

    [LoggerMessage(LogLevel.Information, "The host was not reached at {Place}: {Why}, status {Status}")]
    private partial void LogNotThere(IPEndPoint place, LinkFailure why, int status);

    [LoggerMessage(LogLevel.Information, "{Place} could not be tried")]
    private partial void LogCannotTry(Exception fault, IPEndPoint place);

    [LoggerMessage(LogLevel.Error, "The part for encrypted connections cannot be used")]
    private partial void LogNoLibrary(Exception fault);

    [LoggerMessage(LogLevel.Warning, "The connection to the host broke off")]
    private partial void LogBroken(Exception fault);
}
