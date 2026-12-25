using System.Security.Cryptography;
using System.Text;
using System.Threading.Channels;
using Microsoft.Extensions.Logging;
using Phylum.Launcher.Application.Friends;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Domain.Profiles;
using Phylum.Launcher.Infrastructure.Files;
using Phylum.Launcher.Quic;

namespace Phylum.Launcher.Infrastructure.Friends;

/// <summary>We are on a friend's server. Our progress comes home during the game already, so little is lost if the line breaks.</summary>
internal sealed partial class Visit : IVisit
{
    private static readonly TimeSpan TicketTime = TimeSpan.FromSeconds(10), GoodbyeTime = TimeSpan.FromSeconds(30);

    private readonly QuicLink _link;
    private readonly QuicByteStream _stream;
    private readonly Wire _wire;
    private readonly GuestRelay _relay;
    private readonly Profile _profile;
    private readonly ISaveStore _saves;
    private readonly LauncherFolders _folders;
    private readonly IDisposable _alone;
    private readonly ILogger _logger;
    private readonly CancellationTokenSource _stop = new();
    private readonly Channel<SignInTicket> _tickets = Channel.CreateBounded<SignInTicket>(new BoundedChannelOptions(1) { FullMode = BoundedChannelFullMode.DropOldest });
    private readonly TaskCompletionSource<bool> _goodbye = new(TaskCreationOptions.RunContinuationsAsynchronously);
    private readonly Task _reading;
    private bool _hasBackup;
    private bool _isDisposed;

    public Visit(QuicLink link, QuicByteStream stream, Wire wire, GuestRelay relay, SaveKey account, Profile profile, ISaveStore saves, LauncherFolders folders, IDisposable alone, ILogger logger)
    {
        (_link, _stream, _wire, _relay, Account, _profile, _saves, _folders, _alone, _logger) = (link, stream, wire, relay, account, profile, saves, folders, alone, logger);
        _reading = ReadAsync();
    }

    public ServerPorts Ports => _relay.Ports;

    public SaveKey Account { get; }

    public async Task<SignInTicket> NewTicketAsync()
    {
        using var time = CancellationTokenSource.CreateLinkedTokenSource(_stop.Token);
        time.CancelAfter(TicketTime);
        try
        {
            await _wire.SendAsync(MessageKind.TicketPlease, ReadOnlyMemory<byte>.Empty, time.Token);
            return await _tickets.Reader.ReadAsync(time.Token);
        }
        catch (Exception fault) when (fault is IOException or OperationCanceledException or ChannelClosedException)
        {
            LogNoTicket(fault);
            return SignInTicket.New();  // Nobody knows it, so the game says that it could not sign in
        }
    }

    public async Task<bool> LeaveAsync()
    {
        try
        {
            await _relay.DisposeAsync();  // The host's server stores our progress once the game's connections are gone
            using var time = new CancellationTokenSource(GoodbyeTime);
            await _wire.SendAsync(MessageKind.Leaving, ReadOnlyMemory<byte>.Empty, time.Token);
            return await _goodbye.Task.WaitAsync(time.Token);
        }
        catch (Exception fault) when (fault is IOException or OperationCanceledException)
        {
            LogNoGoodbye(fault);
            return false;
        }
    }

    public async ValueTask DisposeAsync()
    {
        if (_isDisposed)
        {
            return;
        }
        _isDisposed = true;
        await _relay.DisposeAsync();
        await _stop.CancelAsync();
        await _reading;
        _wire.Dispose();
        await _stream.DisposeAsync();
        await _link.DisposeAsync();
        _stop.Dispose();
        _alone.Dispose();
    }

    private async Task ReadAsync()
    {
        try
        {
            while (true)
            {
                var (kind, content) = await _wire.ReceiveAsync(_stop.Token);
                switch (kind)
                {
                    case MessageKind.Ticket when SignInTicket.TryRead(Encoding.ASCII.GetString(content), out var ticket):
                        _tickets.Writer.TryWrite(ticket);
                        break;
                    case MessageKind.Save:
                        await StoreAsync(content);
                        break;
                    case MessageKind.Bye:
                        _goodbye.TrySetResult(true);
                        return;
                    default:
                        throw new InvalidDataException($"The host's launcher sent {kind} at the wrong time.");
                }
            }
        }
        catch (Exception fault) when (fault is IOException or OperationCanceledException or ObjectDisposedException)
        {
            _goodbye.TrySetResult(false);
        }
        finally
        {
            _tickets.Writer.TryComplete();
        }
    }

    private async Task StoreAsync(byte[] returned)
    {
        var ours = await _saves.ReadAsync(_profile.Save, _stop.Token);
        if (FriendSave.ForHome(returned, ours, _profile.Name) is not { } save)
        {
            throw new InvalidDataException("The host's launcher sent progress that is none.");
        }
        if (!_hasBackup && ours is not null)
        {
            // The host could send anything, and has the game's word for it. So what we came with is kept
            await SafeFile.WriteAsync(Path.Combine(_folders.Data, "before-visit", _profile.Save.Value + ".xml"), ours, _stop.Token);
            _hasBackup = true;
        }
        await _saves.WriteAsync(_profile.Save, save, _stop.Token);
        var stored = await _saves.ReadAsync(_profile.Save, _stop.Token);
        await _wire.SendAsync(MessageKind.Kept, SHA256.HashData(stored!), _stop.Token);
    }

    [LoggerMessage(LogLevel.Warning, "The host gave no ticket")]
    private partial void LogNoTicket(Exception fault);

    [LoggerMessage(LogLevel.Warning, "The host did not say goodbye. The progress is as it came last")]
    private partial void LogNoGoodbye(Exception fault);
}
