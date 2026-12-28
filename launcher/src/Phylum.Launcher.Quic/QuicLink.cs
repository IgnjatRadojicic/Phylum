using System.Net;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Security.Cryptography.X509Certificates;
using System.Threading.Channels;
using Microsoft.Quic;

namespace Phylum.Launcher.Quic;

/// <summary>Receives a packet. The bytes are only there during the call.</summary>
public delegate void DatagramHandler(ReadOnlySpan<byte> packet);

/// <summary>
/// One encrypted connection to another launcher. Both sides have proven their keys. It carries streams, where everything
/// arrives in order, and datagrams, which may get lost as on the network itself but never wait for a lost one.
/// </summary>
public sealed class QuicLink : IAsyncDisposable
{
    /// <summary>Packets on their way out. When the network takes none, the oldest news of a level are worth nothing.</summary>
    private const int MostDatagramsUnderWay = 512;

    private readonly TaskCompletionSource<bool> _ready = new(TaskCreationOptions.RunContinuationsAsynchronously);
    private readonly TaskCompletionSource _closed = new(TaskCreationOptions.RunContinuationsAsynchronously);
    private readonly Channel<QuicByteStream> _streams = Channel.CreateUnbounded<QuicByteStream>();
    private readonly Lock _gate = new();
    private readonly byte[]? _expectedKeyHash;
    private readonly GCHandle _self;
    private unsafe QUIC_HANDLE* _handle;
    private unsafe QUIC_HANDLE* _configuration;
    private int _datagramsUnderWay;
    private volatile int _largestDatagram;
    private int _isDisposed;
    private (LinkFailure Why, int Status) _failure = (LinkFailure.NoAnswer, 0);  // Until we know better

    private unsafe QuicLink(QUIC_HANDLE* handle, IPEndPoint remote, byte[]? expectedKeyHash)
    {
        _handle = handle;
        _expectedKeyHash = expectedKeyHash;
        Remote = remote;
        _self = GCHandle.Alloc(this);
    }

    public IPEndPoint Remote { get; }

    /// <summary>The other side's public key (SubjectPublicKeyInfo). It has proven that it holds the private one.</summary>
    public byte[] PeerKey { get; private set; } = [];

    /// <summary>Set before the first packet can come, so right after connecting.</summary>
    public DatagramHandler? DatagramReceived { get; set; }

    /// <summary>The largest packet that <see cref="TrySend"/> takes right now. It can grow once the network has shown what it carries.</summary>
    public int LargestDatagram => _largestDatagram;

    /// <summary>Done when the connection is over, whoever ended it.</summary>
    public Task Closed => _closed.Task;

    internal Task<bool> Ready => _ready.Task;

    /// <summary>One that came to our listener.</summary>
    internal static unsafe QuicLink TakeIn(QUIC_HANDLE* handle, IPEndPoint remote)
    {
        var link = new QuicLink(handle, remote, expectedKeyHash: null);
        QuicLibrary.Table.SetCallbackHandler(handle, (delegate* unmanaged[Cdecl]<QUIC_HANDLE*, void*, QUIC_CONNECTION_EVENT*, int>)&OnEvent, (void*)GCHandle.ToIntPtr(link._self));
        return link;
    }

    /// <param name="expectedKeyHash">SHA-256 of the public key that the other side must have, or its first 16 bytes at least. Null: any. It has
    /// proven its key all the same, and <see cref="PeerKey"/> says which one it is.</param>
    /// <param name="failed">Hears why, if there is no connection, and the library's status.</param>
    /// <returns>Null if nobody answered there, or somebody else did.</returns>
    public static async Task<QuicLink?> ConnectAsync(PeerIdentity identity, IPEndPoint host, byte[]? expectedKeyHash, CancellationToken cancellation, Action<LinkFailure, int>? failed = null)
    {
        var link = Start(identity, host, expectedKeyHash);
        using var stop = cancellation.Register(link.ShutDown);
        if (await link.Ready.ConfigureAwait(false))
        {
            return link;
        }
        await link.DisposeAsync().ConfigureAwait(false);
        failed?.Invoke(link._failure.Why, link._failure.Status);
        cancellation.ThrowIfCancellationRequested();
        return null;
    }

    private static unsafe QuicLink Start(PeerIdentity identity, IPEndPoint host, byte[]? expectedKeyHash)
    {
        ArgumentOutOfRangeException.ThrowIfLessThan(expectedKeyHash?.Length ?? 16, 16);
        var configuration = QuicLibrary.OpenConfiguration(identity, isClient: true);
        var link = new QuicLink(null, host, expectedKeyHash) { _configuration = configuration };
        QUIC_HANDLE* handle;
        var status = QuicLibrary.Table.ConnectionOpen(QuicLibrary.Handle, &OnEvent, (void*)GCHandle.ToIntPtr(link._self), &handle);
        if (MsQuic.StatusSucceeded(status))
        {
            link._handle = handle;
            var address = QuicAddress.Of(host);
            var name = stackalloc sbyte[] { (sbyte)'p', 0 };  // Says nothing. Every launcher sends the same
            status = QuicLibrary.Table.SetParam(handle, MsQuic.QUIC_PARAM_CONN_REMOTE_ADDRESS, (uint)sizeof(QuicAddr), &address);
            if (MsQuic.StatusSucceeded(status))
            {
                status = QuicLibrary.Table.ConnectionStart(handle, configuration, (ushort)address.Family, name, (ushort)host.Port);
            }
        }
        if (MsQuic.StatusFailed(status))
        {
            link._failure = (LinkFailure.Other, status);
            link._ready.TrySetResult(false);
            link._closed.TrySetResult();
        }
        return link;
    }

    /// <exception cref="IOException">The connection is over.</exception>
    public async Task<QuicByteStream> OpenStreamAsync(CancellationToken cancellation = default)
    {
        var stream = OpenStream();
        await stream.Started.WaitAsync(cancellation).ConfigureAwait(false);
        return stream;
    }

    private unsafe QuicByteStream OpenStream()
    {
        lock (_gate)
        {
            ObjectDisposedException.ThrowIf(_isDisposed != 0, this);
            return _handle is null || _closed.Task.IsCompleted ? throw new IOException("The connection is over.") : QuicByteStream.Open(_handle);
        }
    }

    /// <summary>The next stream that the other side opened.</summary>
    /// <exception cref="ChannelClosedException">The connection is over.</exception>
    public ValueTask<QuicByteStream> AcceptStreamAsync(CancellationToken cancellation = default) => _streams.Reader.ReadAsync(cancellation);

    /// <returns>Whether it is on its way. False if it is too large, too many wait, or the connection is over.</returns>
    public unsafe bool TrySend(ReadOnlySpan<byte> head, ReadOnlySpan<byte> packet)
    {
        var length = head.Length + packet.Length;
        if (length > _largestDatagram || Volatile.Read(ref _datagramsUnderWay) >= MostDatagramsUnderWay)
        {
            return false;
        }
        // The library keeps the bytes until it says that they are out. It gets a block of its own: its note, then the bytes
        var block = (byte*)NativeMemory.Alloc((nuint)(sizeof(QUIC_BUFFER) + length));
        var note = (QUIC_BUFFER*)block;
        note->Buffer = block + sizeof(QUIC_BUFFER);
        note->Length = (uint)length;
        head.CopyTo(note->Span);
        packet.CopyTo(note->Span[head.Length..]);
        Interlocked.Increment(ref _datagramsUnderWay);
        lock (_gate)
        {
            if (_handle is not null && !_closed.Task.IsCompleted
                && MsQuic.StatusSucceeded(QuicLibrary.Table.DatagramSend(_handle, note, 1, QUIC_SEND_FLAGS.DGRAM_PRIORITY, block)))
            {
                return true;
            }
        }
        Interlocked.Decrement(ref _datagramsUnderWay);
        NativeMemory.Free(block);
        return false;
    }

    /// <summary>How many streams the other side may have open at once. One until this is called, so that a stranger cannot keep us busy.</summary>
    public unsafe void AllowStreams(ushort count)
    {
        var settings = new QUIC_SETTINGS { PeerBidiStreamCount = count };
        settings.IsSet.PeerBidiStreamCount = 1;
        lock (_gate)
        {
            if (_handle is not null && !_closed.Task.IsCompleted)
            {
                QuicLibrary.Table.SetParam(_handle, MsQuic.QUIC_PARAM_CONN_SETTINGS, (uint)sizeof(QUIC_SETTINGS), &settings);
            }
        }
    }

    /// <summary>Ends it for both sides. Everything that waits for the other side ends with an error.</summary>
    public void Close() => ShutDown();

    /// <summary>The library keeps this one for itself: it could not be taken in.</summary>
    internal unsafe void Forget()
    {
        lock (_gate)
        {
            _handle = null;
        }
        _ready.TrySetResult(false);
        _closed.TrySetResult();
    }

    /// <summary>How long an answer takes, as the connection has measured it.</summary>
    public TimeSpan RoundTrip => TimeSpan.FromMicroseconds(Numbers.Rtt);

    /// <summary>Whether the host has made us show first that our address is really ours.</summary>
    internal bool HasShownAddress => Numbers.StatelessRetry != 0;

    private unsafe QUIC_STATISTICS_V2 Numbers
    {
        get
        {
            QUIC_STATISTICS_V2 numbers;
            var size = (uint)sizeof(QUIC_STATISTICS_V2);
            lock (_gate)
            {
                return _handle is not null && MsQuic.StatusSucceeded(QuicLibrary.Table.GetParam(_handle, MsQuic.QUIC_PARAM_CONN_STATISTICS_V2, &size, &numbers)) ? numbers : default;
            }
        }
    }

    public async ValueTask DisposeAsync()
    {
        if (Interlocked.Exchange(ref _isDisposed, 1) != 0)
        {
            await _closed.Task.ConfigureAwait(false);
            return;
        }
        ShutDown();
        await _closed.Task.ConfigureAwait(false);
        Release();
        _streams.Writer.TryComplete();
        while (_streams.Reader.TryRead(out var stream))
        {
            await stream.DisposeAsync().ConfigureAwait(false);
        }
    }

    private unsafe void ShutDown()
    {
        lock (_gate)
        {
            if (_handle is not null && !_closed.Task.IsCompleted)
            {
                QuicLibrary.Table.ConnectionShutdown(_handle, QUIC_CONNECTION_SHUTDOWN_FLAGS.NONE, 0);
            }
        }
    }

    private unsafe void Release()
    {
        QUIC_HANDLE* handle;
        lock (_gate)
        {
            handle = _handle;
            _handle = null;
        }
        if (handle is not null)
        {
            QuicLibrary.Table.ConnectionClose(handle);  // Returns only after the last call of OnEvent
        }
        if (_configuration is not null)
        {
            QuicLibrary.Table.ConfigurationClose(_configuration);
        }
        _self.Free();
    }

    [UnmanagedCallersOnly(CallConvs = [typeof(CallConvCdecl)])]
    private static unsafe int OnEvent(QUIC_HANDLE* connection, void* context, QUIC_CONNECTION_EVENT* what)
    {
        try
        {
            return ((QuicLink)GCHandle.FromIntPtr((nint)context).Target!).Handle(what);
        }
        catch (Exception)
        {
            return MsQuic.QUIC_STATUS_INTERNAL_ERROR;  // Nothing of ours may leave a call that comes from the library
        }
    }

    private unsafe int Handle(QUIC_CONNECTION_EVENT* what)
    {
        switch (what->Type)
        {
            case QUIC_CONNECTION_EVENT_TYPE.PEER_CERTIFICATE_RECEIVED:
                if (IsRightKey((QUIC_BUFFER*)what->PEER_CERTIFICATE_RECEIVED.Certificate))
                {
                    return MsQuic.QUIC_STATUS_SUCCESS;
                }
                _failure = (LinkFailure.WrongKey, 0);
                return MsQuic.QUIC_STATUS_BAD_CERTIFICATE;

            case QUIC_CONNECTION_EVENT_TYPE.CONNECTED:
                // Without a certificate there was nothing to refuse until now
                if (PeerKey.Length == 0)
                {
                    ShutDown();
                }
                else
                {
                    _ready.TrySetResult(true);
                }
                break;

            case QUIC_CONNECTION_EVENT_TYPE.DATAGRAM_STATE_CHANGED:
                _largestDatagram = what->DATAGRAM_STATE_CHANGED.SendEnabled != 0 ? what->DATAGRAM_STATE_CHANGED.MaxSendLength : 0;
                break;

            case QUIC_CONNECTION_EVENT_TYPE.DATAGRAM_RECEIVED:
                DatagramReceived?.Invoke(what->DATAGRAM_RECEIVED.Buffer->Span);
                break;

            // Of all it says about a packet, these two come first and only one of them
            case QUIC_CONNECTION_EVENT_TYPE.DATAGRAM_SEND_STATE_CHANGED
                when what->DATAGRAM_SEND_STATE_CHANGED.State is QUIC_DATAGRAM_SEND_STATE.SENT or QUIC_DATAGRAM_SEND_STATE.CANCELED:
                Interlocked.Decrement(ref _datagramsUnderWay);
                NativeMemory.Free(what->DATAGRAM_SEND_STATE_CHANGED.ClientContext);
                what->DATAGRAM_SEND_STATE_CHANGED.ClientContext = null;
                break;

            case QUIC_CONNECTION_EVENT_TYPE.PEER_STREAM_STARTED:
                var stream = QuicByteStream.TakeIn(what->PEER_STREAM_STARTED.Stream);
                if (!_streams.Writer.TryWrite(stream))
                {
                    stream.Dispose();
                }
                break;

            case QUIC_CONNECTION_EVENT_TYPE.SHUTDOWN_INITIATED_BY_TRANSPORT when _failure.Why != LinkFailure.WrongKey:
                var status = what->SHUTDOWN_INITIATED_BY_TRANSPORT.Status;
                _failure = (ReasonFor(status), status);
                break;

            case QUIC_CONNECTION_EVENT_TYPE.SHUTDOWN_COMPLETE:
                _ready.TrySetResult(false);
                _streams.Writer.TryComplete();
                _closed.TrySetResult();
                break;
        }
        return MsQuic.QUIC_STATUS_SUCCESS;
    }

    private static LinkFailure ReasonFor(int status) =>
        status == MsQuic.QUIC_STATUS_CONNECTION_REFUSED || status == MsQuic.QUIC_STATUS_UNREACHABLE ? LinkFailure.Refused
        : status == MsQuic.QUIC_STATUS_CONNECTION_TIMEOUT || status == MsQuic.QUIC_STATUS_CONNECTION_IDLE ? LinkFailure.NoAnswer
        : LinkFailure.Other;

    private unsafe bool IsRightKey(QUIC_BUFFER* certificate)
    {
        if (certificate is null)
        {
            return false;
        }
        try
        {
            using var shown = X509CertificateLoader.LoadCertificate(certificate->Span);
            var key = shown.PublicKey.ExportSubjectPublicKeyInfo();
            if (_expectedKeyHash is not null && !CryptographicOperations.FixedTimeEquals(SHA256.HashData(key).AsSpan(.._expectedKeyHash.Length), _expectedKeyHash))
            {
                return false;
            }
            PeerKey = key;
            return true;
        }
        catch (CryptographicException)
        {
            return false;
        }
    }
}
