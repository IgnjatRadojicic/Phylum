using System.Net;
using System.Security.Cryptography;
using System.Text;
using System.Threading.Channels;
using Microsoft.Extensions.Logging;
using Phylum.Launcher.Application.Friends;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Domain.Profiles;
using Phylum.Launcher.Quic;

namespace Phylum.Launcher.Infrastructure.Friends;

/// <summary>One friend on our server, from the welcome until their progress is back with them.</summary>
internal sealed partial class Stay(QuicLink link, Wire wire, Visitor visitor, Admission.Welcome welcome, IPAddress address, IEntry entry, IServerSession server, ISaveStore saves, KnownSaves known, LauncherFolders folders, TimeProvider clock, ILogger logger) : IDisposable
{
    /// <summary>So often the friend gets their progress while they play, if there is any. If the line breaks, no more than this is missing with them.</summary>
    private static readonly TimeSpan NewsEvery = TimeSpan.FromSeconds(20);

    /// <summary>
    /// How long each part of the goodbye may take. Whoever does not answer gets no more than <see cref="Longest"/> in all:
    /// a friend must not be able to keep the host's server open.
    /// </summary>
    private static readonly TimeSpan GameCloses = TimeSpan.FromSeconds(3), Goodbye = TimeSpan.FromSeconds(25), SaveComes = TimeSpan.FromMinutes(2), Longest = TimeSpan.FromSeconds(40);

    /// <summary>More connections than the game ever has open.</summary>
    private const ushort GameStreams = 64;

    /// <summary>The looks that the friend has at home, or got from us.</summary>
    private readonly HashSet<HeroLookId> _theirLooks = [];

    private readonly TaskCompletionSource _shouldEnd = new(TaskCreationOptions.RunContinuationsAsynchronously), _hasEnded = new(TaskCreationOptions.RunContinuationsAsynchronously);
    /// <summary>The server takes a moment to notice that the game's connections are gone.</summary>
    private static readonly TimeSpan SignOff = TimeSpan.FromMilliseconds(500);

    /// <summary>In one stay. Nobody needs more.</summary>
    private const int MostRecoveryCodes = 5;

    private readonly SaveKey _account = welcome.Account;
    private int _recoveryCodes;
    private string? _why;
    private byte[] _lastSent = [], _lastKept = [];

    public Visitor Visitor => visitor;

    public SaveKey Account => _account;

    public IServerSession Server => server;

    /// <summary>Whether the game server has let go of them. Not if their line broke: they may be back in a moment.</summary>
    public bool IsReleased { get; private set; }

    public void Dispose() => _hasEnded.TrySetResult();

    /// <summary>Sends them home with their progress, and waits until they are gone.</summary>
    /// <param name="why">Only if the host sends them away.</param>
    public async Task EndAsync(string? why = null)
    {
        _why ??= why;
        _shouldEnd.TrySetResult();
        if (await Task.WhenAny(_hasEnded.Task, Task.Delay(Longest)) != _hasEnded.Task)
        {
            link.Close();  // Whatever we wait for now ends with an error
            await _hasEnded.Task;
        }
    }

    public async Task RunAsync(Hello hello, Action changed, CancellationToken cancellation)
    {
        var ports = server.Ports;
        var isOursNewer = welcome.StaysHere || await ReadOursAsync(cancellation) is not null
            && (await known.ContainsAsync(visitor.Key, hello.Save, cancellation) || await known.ContainsAsync(visitor.Key, hello.Last, cancellation));
        var needsSave = !isOursNewer;
        _theirLooks.UnionWith(Wire.Unpack(hello.Looks));
        var missing = _theirLooks.Where(look => needsSave && !saves.HasLook(look)).ToHashSet();
        var friend = welcome.Host;
        await wire.SendAsync(new Answer(AnswerKind.Welcome, _account.Value, ports.Web, ports.Redirector, ports.Quality, ports.Connections, ports.Levels, needsSave, Wire.Pack(missing),
            StaysHere: welcome.StaysHere, NeedsRecovery: welcome.NeedsRecoveryCode, IsFriend: friend is not null, HostName: friend?.Name.Value, HostPicture: friend?.Picture?.Number), cancellation);
        if (needsSave)
        {
            using var time = CancellationTokenSource.CreateLinkedTokenSource(cancellation);
            time.CancelAfter(SaveComes);
            var receiving = ReceiveSaveAsync(missing, time);
            if (await Task.WhenAny(receiving, _shouldEnd.Task) != receiving)
            {
                await time.CancelAsync();  // Nothing of theirs is here yet, so there is nothing to send home either
            }
            var sent = await receiving;
            await StoreAsync(sent, cancellation);
            await wire.SendAsync(MessageKind.Kept, KnownSaves.HashOf(sent), cancellation);
        }
        link.AllowStreams(GameStreams);
        changed();

        await using var relay = new HostRelay(link, ports, server.OpenLine(address));
        var messages = Channel.CreateBounded<(MessageKind Kind, byte[] Content)>(4);
        using var listening = CancellationTokenSource.CreateLinkedTokenSource(cancellation);
        var reading = ReadAsync(messages.Writer, listening.Token);
        try
        {
            await ServeAsync(relay, messages.Reader, cancellation);
        }
        finally
        {
            await listening.CancelAsync();
            await reading;
        }
    }

    /// <summary>With the looks before it that we have asked for, and no others: they stay on this disk.</summary>
    private async Task<byte[]> ReceiveSaveAsync(HashSet<HeroLookId> missing, CancellationTokenSource time)
    {
        while (true)
        {
            var (kind, content) = await wire.ReceiveAsync(time.Token);
            switch (kind)
            {
                case MessageKind.Save:
                    return content;
                case MessageKind.Look when Wire.ReadLook(content) is var look && missing.Remove(look.Id):
                    await saves.KeepLookAsync(look, time.Token);
                    time.CancelAfter(SaveComes);  // Many of them on a slow line may take longer than one save
                    break;
                default:
                    throw new WireException($"The other launcher sent {kind} in place of its progress.");
            }
        }
    }

    private async Task ServeAsync(HostRelay relay, ChannelReader<(MessageKind Kind, byte[] Content)> messages, CancellationToken cancellation)
    {
        using var news = new PeriodicTimer(NewsEvery);
        var isTime = news.WaitForNextTickAsync(cancellation).AsTask();
        while (!_shouldEnd.Task.IsCompleted)
        {
            var isMessage = messages.WaitToReadAsync(cancellation).AsTask();
            await Task.WhenAny(isMessage, isTime, _shouldEnd.Task);
            if (isTime.IsCompleted)
            {
                await SendNewsAsync(cancellation);
                isTime = news.WaitForNextTickAsync(cancellation).AsTask();
            }
            if (!isMessage.IsCompleted)
            {
                continue;
            }
            if (!await isMessage)
            {
                return;  // The line is broken. What we have stays here for when they come back
            }
            while (messages.TryRead(out var message))
            {
                if (!await TakeAsync(message.Kind, message.Content, cancellation))
                {
                    _shouldEnd.TrySetResult();
                }
            }
        }
        await SayGoodbyeAsync(relay, messages, cancellation);
    }

    /// <returns>False once they want to leave.</returns>
    private async Task<bool> TakeAsync(MessageKind kind, byte[] content, CancellationToken cancellation)
    {
        switch (kind)
        {
            case MessageKind.TicketPlease:
                if (welcome.MutedUntil - clock.GetUtcNow() is { Ticks: > 0 } left)
                {
                    await server.MuteAsync(_account, left);  // It may have started anew since
                }
                var ticket = SignInTicket.New();
                await server.AdmitAsync(new Player(_account, visitor.Name, visitor.Picture, visitor.ShowsNewItems), ticket);
                await wire.SendAsync(MessageKind.Ticket, Encoding.ASCII.GetBytes(ticket.Value), cancellation);
                return true;

            case MessageKind.RecoveryPlease when ++_recoveryCodes <= MostRecoveryCodes && await entry.NewRecoveryCodeAsync(visitor.Key, cancellation) is { } code:
                await wire.SendAsync(MessageKind.Recovery, Encoding.ASCII.GetBytes(code.ToCode()), cancellation);
                return true;

            case MessageKind.RecoveryKept:
                await entry.ConfirmRecoveryCodeAsync(visitor.Key, cancellation);
                return true;

            case MessageKind.Kept:
                _lastKept = content;
                return true;

            case MessageKind.Leaving:
                return false;

            default:
                throw new WireException($"The other launcher sent {kind} at the wrong time.");
        }
    }

    private async Task SayGoodbyeAsync(HostRelay relay, ChannelReader<(MessageKind Kind, byte[] Content)> messages, CancellationToken cancellation)
    {
        // Their game is closed, or its connections end now. Either way the server signs them off and stores
        for (var waited = TimeSpan.Zero; relay.Connections > 0 && waited < GameCloses; waited += TimeSpan.FromMilliseconds(100))
        {
            await Task.Delay(100, cancellation);
        }
        await relay.DisposeAsync();
        await Task.Delay(SignOff, cancellation);
        IsReleased = await server.ReleaseAsync(_account, cancellation);
        await SendNewsAsync(cancellation);
        using var time = CancellationTokenSource.CreateLinkedTokenSource(cancellation);
        time.CancelAfter(Goodbye);
        try
        {
            while (!_lastKept.AsSpan().SequenceEqual(_lastSent) && await messages.WaitToReadAsync(time.Token))
            {
                while (messages.TryRead(out var message))
                {
                    if (message.Kind == MessageKind.Kept)
                    {
                        _lastKept = message.Content;
                    }
                }
            }
        }
        catch (OperationCanceledException) when (!cancellation.IsCancellationRequested)
        {
            LogNotKept(visitor.Name.Value);
        }
        if (!IsReleased)
        {
            LogNotReleased(visitor.Name.Value);
            return;  // Without a goodbye: that would tell them that nothing is missing
        }
        await wire.SendAsync(MessageKind.Bye, Encoding.UTF8.GetBytes(_why ?? ""), cancellation);
        await Task.WhenAny(link.Closed, Task.Delay(TimeSpan.FromSeconds(2), cancellation));  // They hang up once they have read it
    }

    /// <summary>If there is any.</summary>
    private async Task SendNewsAsync(CancellationToken cancellation)
    {
        if (welcome.StaysHere || await ReadOursAsync(cancellation) is not { } save || SHA256.HashData(save) is var hash && hash.AsSpan().SequenceEqual(_lastSent))
        {
            return;
        }
        foreach (var id in saves.LooksOf(save).Where(look => !_theirLooks.Contains(look)))
        {
            if (await saves.ReadLookAsync(id, cancellation) is { } look)
            {
                await wire.SendAsync(look, cancellation);
                _theirLooks.Add(id);
            }
        }
        await known.AddAsync(visitor.Key, hash, cancellation);  // Before it goes out: they may get it and we never hear of it
        await wire.SendAsync(MessageKind.Save, save, cancellation);
        _lastSent = hash;
    }

    private async Task StoreAsync(byte[] sent, CancellationToken cancellation)
    {
        var before = await ReadOursAsync(cancellation);
        var save = sent.Length == 0 ? null : FriendSave.ForHost(sent, before, visitor.Name) ?? throw new WireException("The other launcher sent progress that is none.");
        // The server may still have them as they were at an earlier visit, and would write that over this one
        if (!await server.ReleaseAsync(_account, cancellation))
        {
            throw new WireException("The server did not let go of the player.");
        }
        if (await ReadOursAsync(cancellation) is { } released)
        {
            await Backups.KeepAsync(folders, Backups.BeforeFriendsCame, _account, released, cancellation);
        }
        if (save is null)
        {
            await saves.DeleteAsync(_account, cancellation);  // They start anew, or have never played
        }
        else
        {
            await saves.WriteAsync(_account, save, cancellation);
        }
        await known.BeginAsync(visitor.Key, KnownSaves.HashOf(sent), cancellation);
    }

    /// <summary>Our copy of their progress. A damaged one is as good as none, or they could never come in again.</summary>
    private async Task<byte[]?> ReadOursAsync(CancellationToken cancellation)
    {
        try
        {
            return await saves.ReadAsync(_account, cancellation);
        }
        catch (InvalidDataException fault)
        {
            LogDamaged(fault, visitor.Name.Value);
            return null;
        }
    }

    private async Task ReadAsync(ChannelWriter<(MessageKind, byte[])> messages, CancellationToken cancellation)
    {
        try
        {
            while (true)
            {
                await messages.WriteAsync(await wire.ReceiveWordAsync(cancellation), cancellation);
            }
        }
        catch (Exception fault) when (fault is IOException or OperationCanceledException or ObjectDisposedException)
        {
            messages.TryComplete();
        }
    }

    [LoggerMessage(LogLevel.Error, "The copy of {Name}'s progress on this computer is damaged")]
    private partial void LogDamaged(Exception fault, string name);

    [LoggerMessage(LogLevel.Warning, "The server did not let go of {Name}. Their last progress may be missing")]
    private partial void LogNotReleased(string name);

    [LoggerMessage(LogLevel.Warning, "{Name} did not tell that their progress has arrived. It stays here for when they come back")]
    private partial void LogNotKept(string name);
}
