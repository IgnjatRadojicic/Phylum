using System.Text;
using System.Threading.Channels;
using Microsoft.Extensions.Logging;
using Phylum.Launcher.Application.Friends;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Domain.Friends;
using Phylum.Launcher.Domain.Profiles;
using Phylum.Launcher.Domain.Servers;
using Phylum.Launcher.Quic;

namespace Phylum.Launcher.Infrastructure.Friends;

/// <summary>We are on a friend's server. Our progress comes home during the game already, so little is lost if the line breaks.</summary>
internal sealed partial class Visit : IVisit
{
    private static readonly TimeSpan TicketTime = TimeSpan.FromSeconds(10), GoodbyeTime = TimeSpan.FromSeconds(45);

    private readonly QuicLink _link;
    private readonly QuicByteStream _stream;
    private readonly Wire _wire;
    private readonly GuestRelay _relay;
    private readonly Profile _profile;
    private readonly KeyFingerprint _host;
    private readonly ISaveStore _saves;
    private readonly LauncherFolders _folders;
    private readonly IDisposable _alone;
    private readonly bool _isRestored, _staysThere;
    private readonly ILogger _logger;
    private readonly CancellationTokenSource _stop = new();
    private readonly Channel<SignInTicket> _tickets = Channel.CreateBounded<SignInTicket>(new BoundedChannelOptions(1) { FullMode = BoundedChannelFullMode.DropOldest });
    private readonly Channel<RecoveryCode> _recoveryCodes = Channel.CreateBounded<RecoveryCode>(new BoundedChannelOptions(1) { FullMode = BoundedChannelFullMode.DropOldest });
    private readonly TaskCompletionSource<bool> _goodbye = new(TaskCreationOptions.RunContinuationsAsynchronously);
    private readonly Task _reading;
    private bool _hasBackup;
    private int _looks;
    private bool _isDisposed;

    /// <param name="staysThere">Whether our progress there is the server's. Then it may send us none: ours at home is another one.</param>
    /// <param name="isRestored">Whether we went back to an earlier version, and this host has to take it first (<see cref="Restored"/>).</param>
    public Visit(QuicLink link, QuicByteStream stream, Wire wire, GuestRelay relay, SaveKey account, Profile profile, KeyFingerprint host, ISaveStore saves, LauncherFolders folders, IDisposable alone, bool isRestored, bool staysThere, bool needsRecoveryCode, ILogger logger)
    {
        (_link, _stream, _wire, _relay, Account, _profile, _host, _saves, _folders, _alone, _isRestored, _staysThere, NeedsRecoveryCode, _logger) = (link, stream, wire, relay, account, profile, host, saves, folders, alone, isRestored, staysThere, needsRecoveryCode, logger);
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
            while (_tickets.Reader.TryRead(out _))
            {
                // One that came too late for the last question. The server has forgotten it by now
            }
            await _wire.SendAsync(MessageKind.TicketPlease, ReadOnlyMemory<byte>.Empty, time.Token);
            return await _tickets.Reader.ReadAsync(time.Token);
        }
        catch (Exception fault) when (fault is IOException or OperationCanceledException or ChannelClosedException)
        {
            LogNoTicket(fault);
            return SignInTicket.New();  // Nobody knows it, so the game says that it could not sign in
        }
    }

    public bool NeedsRecoveryCode { get; }

    public async Task<RecoveryCode?> NewRecoveryCodeAsync()
    {
        using var time = CancellationTokenSource.CreateLinkedTokenSource(_stop.Token);
        time.CancelAfter(TicketTime);
        try
        {
            await _wire.SendAsync(MessageKind.RecoveryPlease, ReadOnlyMemory<byte>.Empty, time.Token);
            return await _recoveryCodes.Reader.ReadAsync(time.Token);
        }
        catch (Exception fault) when (fault is IOException or OperationCanceledException or ChannelClosedException)
        {
            LogNoRecoveryCode(fault);
            return null;
        }
    }

    public async Task ConfirmRecoveryCodeAsync()
    {
        try
        {
            await _wire.SendAsync(MessageKind.RecoveryKept, ReadOnlyMemory<byte>.Empty, _stop.Token);
        }
        catch (IOException fault)
        {
            LogNoRecoveryCode(fault);  // Then the server makes another one at the next visit. This one works as well until then
        }
    }

    public string? LastWord { get; private set; }

    public async Task<bool> LeaveAsync()
    {
        try
        {
            await _relay.DisposeAsync();  // The host's server stores our progress once the game's connections are gone
            using var time = new CancellationTokenSource(GoodbyeTime);
            if (!_goodbye.Task.IsCompleted)  // The host may have closed before us, and has said it then
            {
                try
                {
                    await _wire.SendAsync(MessageKind.Leaving, ReadOnlyMemory<byte>.Empty, time.Token);
                }
                catch (IOException)
                {
                    // Gone. Whether the goodbye was among the last that came, the reader knows
                }
            }
            if (await _goodbye.Task.WaitAsync(time.Token))
            {
                return true;
            }
        }
        catch (OperationCanceledException)
        {
            // Too slow
        }
        LogNoGoodbye();
        return false;
    }

    public async ValueTask DisposeAsync()
    {
        if (_isDisposed)
        {
            return;
        }
        _isDisposed = true;
        try
        {
            await _relay.DisposeAsync();
            await _stop.CancelAsync();
            await _reading;
            _wire.Dispose();
            await _stream.DisposeAsync();
            await _link.DisposeAsync();
            _stop.Dispose();
        }
        finally
        {
            _alone.Dispose();  // Else nobody can play until the launcher is started again
        }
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
                    case MessageKind.Recovery when RecoveryCode.TryRead(Encoding.ASCII.GetString(content), out var code):
                        _recoveryCodes.Writer.TryWrite(code);
                        break;
                    case MessageKind.Look when !_staysThere && ++_looks <= Wire.MostLooks * 10:
                        await _saves.KeepLookAsync(Wire.ReadLook(content), _stop.Token);
                        break;
                    case MessageKind.Save when !_staysThere:
                        await StoreAsync(content);
                        break;
                    case MessageKind.Kept:
                        if (_isRestored)
                        {
                            await new Restored(_folders).ToldAsync(_profile.Save, _host, _stop.Token);
                        }
                        break;
                    case MessageKind.Bye:
                        LastWord = content.Length > 0 ? FriendVisit.PlainText(Encoding.UTF8.GetString(content)) : null;
                        _goodbye.TrySetResult(true);
                        return;
                    default:
                        throw new WireException($"The host's launcher sent {kind} at the wrong time.");
                }
            }
        }
        catch (WireException fault)
        {
            LogNonsense(fault);
        }
        catch (Exception fault) when (fault is IOException or OperationCanceledException or ObjectDisposedException)
        {
            // Over
        }
#pragma warning disable CA1031  // Such as a full disk. Nobody waits for this task, so it must tell and end the visit itself
        catch (Exception fault)
        {
            LogCannotStore(fault);
        }
#pragma warning restore CA1031
        finally
        {
            _tickets.Writer.TryComplete();
            _recoveryCodes.Writer.TryComplete();
            if (_goodbye.TrySetResult(false))
            {
                _link.Close();  // The host must not wait for an answer that never comes
            }
        }
    }

    private async Task StoreAsync(byte[] returned)
    {
        var ours = await _saves.ReadAsync(_profile.Save, _stop.Token);
        if (FriendSave.ForHome(returned, ours, _profile.Name) is not { } save)
        {
            throw new WireException("The host's launcher sent progress that is none.");
        }
        if (!_hasBackup && ours is not null)
        {
            // The host could send anything, and has the game's word for it. So what we came with is kept
            await Backups.KeepAsync(_folders, BackupReason.BeforeVisit, _profile.Save, ours, _stop.Token);
            _hasBackup = true;
        }
        await _saves.WriteAsync(_profile.Save, save, _stop.Token);
        var stored = await _saves.ReadAsync(_profile.Save, _stop.Token);
        await new LastVisit(_folders).RememberAsync(_profile.Id, _host, returned, stored!, _stop.Token);
        await _wire.SendAsync(MessageKind.Kept, KnownSaves.HashOf(returned), _stop.Token);
    }

    [LoggerMessage(LogLevel.Error, "The progress from the host could not be stored")]
    private partial void LogCannotStore(Exception fault);

    [LoggerMessage(LogLevel.Error, "The visit ends here: the host sent something that cannot be right")]
    private partial void LogNonsense(Exception fault);

    [LoggerMessage(LogLevel.Warning, "The host gave no ticket")]
    private partial void LogNoTicket(Exception fault);

    [LoggerMessage(LogLevel.Warning, "The server gave no recovery code")]
    private partial void LogNoRecoveryCode(Exception fault);

    [LoggerMessage(LogLevel.Warning, "The host did not say goodbye. The progress is as it came last")]
    private partial void LogNoGoodbye();
}
