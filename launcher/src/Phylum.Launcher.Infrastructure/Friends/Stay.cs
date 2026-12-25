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
internal sealed partial class Stay(QuicLink link, Wire wire, Visitor visitor, int place, IServerSession server, ISaveStore saves, KeptSaves kept, ILogger logger) : IDisposable
{
    /// <summary>Where the game wants its levels (docs/signin.md).</summary>
    public const int LevelPort = 3659;

    /// <summary>So often the friend gets their progress while they play, if there is any. If the line breaks, no more than this is missing with them.</summary>
    private static readonly TimeSpan NewsEvery = TimeSpan.FromSeconds(20);

    /// <summary>The server stores a player's progress when their game signs off, but does not say when it has.</summary>
    private static readonly TimeSpan GameCloses = TimeSpan.FromSeconds(6), ServerSaves = TimeSpan.FromSeconds(3), Goodbye = TimeSpan.FromSeconds(10);

    private readonly TaskCompletionSource _shouldEnd = new(TaskCreationOptions.RunContinuationsAsynchronously), _hasEnded = new(TaskCreationOptions.RunContinuationsAsynchronously);
    private readonly SaveKey _account = SaveKey.ForFriend(visitor.Key);
    private byte[] _lastSent = [];

    public Visitor Visitor => visitor;

    /// <summary>The last part of their address on this computer, 127.0.0.x.</summary>
    public int Place => place;

    public void Dispose() => _hasEnded.TrySetResult();

    /// <summary>Sends them home with their progress, and waits until they are gone.</summary>
    public Task EndAsync()
    {
        _shouldEnd.TrySetResult();
        return _hasEnded.Task;
    }

    /// <param name="theirs">The hash of the progress that they have.</param>
    public async Task RunAsync(byte[]? theirs, Action changed, CancellationToken cancellation)
    {
        var ports = server.Ports;
        var needsSave = !await kept.IsSameAsync(visitor.Key, theirs, cancellation);
        await wire.SendAsync(new Answer(AnswerKind.Welcome, _account.Value, ports.Web, ports.Redirector, ports.Quality, ports.Connections, needsSave), cancellation);
        if (needsSave)
        {
            await StoreAsync(await wire.ReceiveAsync(MessageKind.Save, cancellation), cancellation);
            await kept.SetAsync(visitor.Key, theirs, cancellation);
        }
        changed();

        await using var relay = new HostRelay(link, ports, new IPAddress([127, 0, 0, (byte)place]), LevelPort);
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
                var ticket = SignInTicket.New();
                await server.AdmitAsync(new Player(_account, visitor.Name, visitor.Picture), ticket);
                await wire.SendAsync(MessageKind.Ticket, Encoding.ASCII.GetBytes(ticket.Value), cancellation);
                return true;

            case MessageKind.Kept when content.Length == SHA256.HashSizeInBytes:
                await kept.SetAsync(visitor.Key, content, cancellation);
                return true;

            case MessageKind.Leaving:
                return false;

            default:
                throw new InvalidDataException($"The other launcher sent {kind} at the wrong time.");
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
        await Task.Delay(ServerSaves, cancellation);
        var hasSent = await SendNewsAsync(cancellation);
        using var time = CancellationTokenSource.CreateLinkedTokenSource(cancellation);
        time.CancelAfter(Goodbye);
        try
        {
            while (hasSent && await messages.WaitToReadAsync(time.Token))
            {
                while (messages.TryRead(out var message))
                {
                    if (message.Kind == MessageKind.Kept)
                    {
                        await TakeAsync(message.Kind, message.Content, cancellation);
                        hasSent = false;
                    }
                }
            }
        }
        catch (OperationCanceledException) when (!cancellation.IsCancellationRequested)
        {
            LogNotKept(visitor.Name.Value);
        }
        await wire.SendAsync(MessageKind.Bye, ReadOnlyMemory<byte>.Empty, cancellation);
        await Task.WhenAny(link.Closed, Task.Delay(TimeSpan.FromSeconds(2), cancellation));  // They hang up once they have read it
    }

    /// <returns>Whether there was any.</returns>
    private async Task<bool> SendNewsAsync(CancellationToken cancellation)
    {
        if (await saves.ReadAsync(_account, cancellation) is not { } save || SHA256.HashData(save) is var hash && hash.AsSpan().SequenceEqual(_lastSent))
        {
            return false;
        }
        await wire.SendAsync(MessageKind.Save, save, cancellation);
        _lastSent = hash;
        return true;
    }

    private async Task StoreAsync(byte[] sent, CancellationToken cancellation)
    {
        if (sent.Length == 0)
        {
            await saves.DeleteAsync(_account, cancellation);  // They start anew, or have never played
            return;
        }
        var save = FriendSave.ForHost(sent, visitor.Key, visitor.Name) ?? throw new InvalidDataException("The other launcher sent progress that is none.");
        await saves.WriteAsync(_account, save, cancellation);
    }

    private async Task ReadAsync(ChannelWriter<(MessageKind, byte[])> messages, CancellationToken cancellation)
    {
        try
        {
            while (true)
            {
                await messages.WriteAsync(await wire.ReceiveAsync(cancellation), cancellation);
            }
        }
        catch (Exception fault) when (fault is IOException or OperationCanceledException or ObjectDisposedException)
        {
            messages.TryComplete();
        }
    }

    [LoggerMessage(LogLevel.Warning, "{Name} did not tell that their progress has arrived. It stays here for when they come back")]
    private partial void LogNotKept(string name);
}
