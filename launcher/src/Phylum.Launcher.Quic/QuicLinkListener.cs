using System.Net;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Threading.Channels;
using Microsoft.Quic;

namespace Phylum.Launcher.Quic;

/// <summary>Takes in other launchers on one UDP port. Each has proven its key by the time it comes out of <see cref="AcceptAsync"/>.</summary>
public sealed class QuicLinkListener : IAsyncDisposable
{
    /// <summary>Strangers can knock as fast as they like. Those above it are turned away before any work is done for them.</summary>
    private const int MostWaiting = 64, MostFromOnePlace = 4;

    private readonly Channel<QuicLink> _arrived = Channel.CreateBounded<QuicLink>(new BoundedChannelOptions(MostWaiting) { FullMode = BoundedChannelFullMode.Wait });
    private readonly GCHandle _self;
    private readonly unsafe QUIC_HANDLE* _configuration;
    private readonly unsafe QUIC_HANDLE* _listener;
    private readonly Dictionary<IPAddress, int> _shaking = [];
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
            if (!self.TryBegin(from.Address))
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

    private bool TryBegin(IPAddress from)
    {
        lock (_shaking)
        {
            var before = _shaking.GetValueOrDefault(from);
            if (before >= MostFromOnePlace || _shaking.Values.Sum() >= MostWaiting)
            {
                return false;
            }
            _shaking[from] = before + 1;
            return true;
        }
    }

    private async Task WaitForAsync(QuicLink link, IPAddress from)
    {
        var isKept = await link.Ready.ConfigureAwait(false) && _arrived.Writer.TryWrite(link);
        lock (_shaking)
        {
            if (--_shaking[from] == 0)
            {
                _shaking.Remove(from);
            }
        }
        if (!isKept)
        {
            await link.DisposeAsync().ConfigureAwait(false);
        }
    }
}
