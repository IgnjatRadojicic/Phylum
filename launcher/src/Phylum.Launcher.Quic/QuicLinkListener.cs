using System.Net;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Threading.Channels;
using Microsoft.Quic;

namespace Phylum.Launcher.Quic;

/// <summary>Takes in other launchers on one UDP port. Each has proven its key by the time it comes out of <see cref="AcceptAsync"/>.</summary>
public sealed class QuicLinkListener : IAsyncDisposable
{
    private readonly Channel<QuicLink> _arrived = Channel.CreateBounded<QuicLink>(new BoundedChannelOptions(KnockLimit.Most) { FullMode = BoundedChannelFullMode.Wait });
    private readonly GCHandle _self;
    private readonly unsafe QUIC_HANDLE* _configuration;
    private readonly unsafe QUIC_HANDLE* _listener;
    private readonly KnockLimit _knocks = new();
    private int _isClosed;

    private unsafe QuicLinkListener(PeerIdentity identity, IPEndPoint place)
    {
        _configuration = QuicLibrary.OpenConfiguration(identity, isClient: false);
        _self = GCHandle.Alloc(this);
        try
        {
            QUIC_HANDLE* listener;
            MsQuic.ThrowIfFailure(QuicLibrary.Table.ListenerOpen(QuicLibrary.Handle, &OnEvent, (void*)GCHandle.ToIntPtr(_self), &listener), "listener");
            _listener = listener;
            var address = QuicAddress.Of(place);
            MsQuic.ThrowIfFailure(QuicLibrary.Listen(listener, &address), "listener");
        }
        catch
        {
            if (_listener is not null)
            {
                QuicLibrary.Table.ListenerClose(_listener);
            }
            QuicLibrary.Table.ConfigurationClose(_configuration);
            _self.Free();
            throw;
        }
        QuicAddr used;
        var size = (uint)sizeof(QuicAddr);
        MsQuic.ThrowIfFailure(QuicLibrary.Table.GetParam(_listener, MsQuic.QUIC_PARAM_LISTENER_LOCAL_ADDRESS, &size, &used));
        Port = QuicAddress.Read(&used).Port;
    }

    public int Port { get; }

    /// <summary>
    /// Whether a player was let in from this address lately. Those find a place at the door even if strangers crowd it. Asked on the library's
    /// own threads for every call, so it has to be quick.
    /// </summary>
    public Func<IPAddress, bool> IsKnown { get; set; } = _ => false;

    /// <exception cref="MsQuicException">The port is taken, or the library cannot be used.</exception>
    public static QuicLinkListener Open(PeerIdentity identity, IPEndPoint place) => new(identity, place);

    /// <exception cref="ChannelClosedException">Closed.</exception>
    public ValueTask<QuicLink> AcceptAsync(CancellationToken cancellation) => _arrived.Reader.ReadAsync(cancellation);

    public async ValueTask DisposeAsync()
    {
        if (Interlocked.Exchange(ref _isClosed, 1) != 0)
        {
            return;
        }
        Close();
        _arrived.Writer.TryComplete();
        while (_arrived.Reader.TryRead(out var link))
        {
            await link.DisposeAsync();
        }
    }

    private unsafe void Close()
    {
        QuicLibrary.Table.ListenerClose(_listener);  // Returns only after the last call of OnEvent
        QuicLibrary.Table.ConfigurationClose(_configuration);
        _self.Free();
    }

    [UnmanagedCallersOnly(CallConvs = [typeof(CallConvCdecl)])]
    private static unsafe int OnEvent(QUIC_HANDLE* listener, void* context, QUIC_LISTENER_EVENT* what)
    {
        if (what->Type != QUIC_LISTENER_EVENT_TYPE.NEW_CONNECTION)
        {
            return MsQuic.QUIC_STATUS_SUCCESS;
        }
        try
        {
            var self = (QuicLinkListener)GCHandle.FromIntPtr((nint)context).Target!;
            var from = QuicAddress.Read(what->NEW_CONNECTION.Info->RemoteAddress);
            if (!self._knocks.TryBegin(from.Address, self.IsKnown(from.Address)))
            {
                return MsQuic.QUIC_STATUS_CONNECTION_REFUSED;
            }
            var link = QuicLink.TakeIn(what->NEW_CONNECTION.Connection, from);
            var status = QuicLibrary.Table.ConnectionSetConfiguration(what->NEW_CONNECTION.Connection, self._configuration);
            if (MsQuic.StatusFailed(status))
            {
                link.Forget();  // Refused by our answer, so the library closes it
            }
            _ = self.WaitForAsync(link, from.Address);
            return status;
        }
        catch (Exception)
        {
            return MsQuic.QUIC_STATUS_INTERNAL_ERROR;  // Nothing of ours may leave a call that comes from the library
        }
    }

    private async Task WaitForAsync(QuicLink link, IPAddress from)
    {
        var isKept = await link.Ready.ConfigureAwait(false) && _arrived.Writer.TryWrite(link);
        _knocks.End(from);
        if (!isKept)
        {
            await link.DisposeAsync().ConfigureAwait(false);
        }
    }
}
