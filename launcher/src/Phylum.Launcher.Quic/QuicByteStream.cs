using System.IO.Pipelines;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using Microsoft.Quic;

namespace Phylum.Launcher.Quic;

/// <summary>One stream of a <see cref="QuicLink"/>. One reader and one writer at a time, as with a network stream.</summary>
public sealed class QuicByteStream : Stream
{
    /// <summary>So much may wait here for the reader. Then the other side has to wait, too.</summary>
    private const int MostUnread = 256 * 1024;

    private const int LargestWrite = 64 * 1024;

    private readonly Pipe _received = new(new PipeOptions(pauseWriterThreshold: 0));
    private readonly TaskCompletionSource _started = new(TaskCreationOptions.RunContinuationsAsynchronously);
    private readonly Lock _gate = new();
    private readonly GCHandle _self;
    private unsafe QUIC_HANDLE* _handle;   // Null once the library has let go of it
    private long _unread;
    private ulong _held;            // Bytes we have, but have not told the library so
    private bool _hasEnded;         // Our side has said that nothing more comes
    private bool _isAllHere;        // No more comes from the other side. Only the library's calls use it, one at a time
    private volatile IOException? _fault;  // Why no more comes, if they did not say that this was all
    private int _isDisposed;

    private QuicByteStream()
    {
        _self = GCHandle.Alloc(this);
    }

    internal Task Started => _started.Task;

    private nint Self
    {
        get
        {
            var self = _self;
            return GCHandle.ToIntPtr(self);
        }
    }

    internal static unsafe QuicByteStream Open(QUIC_HANDLE* connection)
    {
        var stream = new QuicByteStream();
        QUIC_HANDLE* handle;
        var status = QuicLibrary.Table.StreamOpen(connection, QUIC_STREAM_OPEN_FLAGS.NONE, &OnEvent, (void*)stream.Self, &handle);
        if (MsQuic.StatusFailed(status))
        {
            GCHandle.FromIntPtr(stream.Self).Free();
            throw new IOException("No stream could be opened.", new MsQuicException(status));
        }
        stream._handle = handle;
        // At once, so that the other side knows of it before anything is written. If it fails, SHUTDOWN_COMPLETE comes
        status = QuicLibrary.Table.StreamStart(handle, QUIC_STREAM_START_FLAGS.IMMEDIATE | QUIC_STREAM_START_FLAGS.SHUTDOWN_ON_FAIL);
        if (MsQuic.StatusFailed(status))
        {
            throw new IOException("No stream could be opened.", new MsQuicException(status));
        }
        return stream;
    }

    internal static unsafe QuicByteStream TakeIn(QUIC_HANDLE* handle)
    {
        var stream = new QuicByteStream { _handle = handle };
        stream._started.TrySetResult();
        QuicLibrary.Table.SetCallbackHandler(handle, (delegate* unmanaged[Cdecl]<QUIC_HANDLE*, void*, QUIC_STREAM_EVENT*, int>)&OnEvent, (void*)stream.Self);
        return stream;
    }

    public override async ValueTask<int> ReadAsync(Memory<byte> buffer, CancellationToken cancellationToken = default)
    {
        var result = await _received.Reader.ReadAsync(cancellationToken).ConfigureAwait(false);
        if (result.IsCompleted && result.Buffer.IsEmpty && _fault is { } fault)
        {
            _received.Reader.AdvanceTo(result.Buffer.End);
            throw new IOException(fault.Message, fault);
        }
        var length = (int)Math.Min(buffer.Length, result.Buffer.Length);
        var taken = result.Buffer.Slice(0, length);
        System.Buffers.BuffersExtensions.CopyTo(taken, buffer.Span);
        _received.Reader.AdvanceTo(taken.End);
        AfterRead(length);
        return length;
    }

    private unsafe void AfterRead(int length)
    {
        lock (_gate)
        {
            _unread -= length;
            if (_held > 0 && _unread <= MostUnread / 2 && _handle is not null)
            {
                var held = _held;
                _held = 0;
                QuicLibrary.Table.StreamReceiveComplete(_handle, held);
            }
        }
    }

    public override async ValueTask WriteAsync(ReadOnlyMemory<byte> buffer, CancellationToken cancellationToken = default)
    {
        for (; buffer.Length > 0; buffer = buffer[Math.Min(buffer.Length, LargestWrite)..])
        {
            cancellationToken.ThrowIfCancellationRequested();
            // Not cancelled halfway: the library has the bytes by then
            if (!await Send(buffer.Span[..Math.Min(buffer.Length, LargestWrite)]).ConfigureAwait(false))
            {
                throw new IOException("The other side does not listen any more.");
            }
        }
    }

    private unsafe Task<bool> Send(ReadOnlySpan<byte> bytes)
    {
        var sent = new TaskCompletionSource<bool>(TaskCreationOptions.RunContinuationsAsynchronously);
        var context = GCHandle.Alloc(sent);
        var block = (byte*)NativeMemory.Alloc((nuint)(sizeof(SendNote) + bytes.Length));
        var note = (SendNote*)block;
        note->Sent = GCHandle.ToIntPtr(context);
        note->Bytes = new QUIC_BUFFER { Buffer = block + sizeof(SendNote), Length = (uint)bytes.Length };
        bytes.CopyTo(note->Bytes.Span);
        lock (_gate)
        {
            if (_handle is not null && !_hasEnded
                && MsQuic.StatusSucceeded(QuicLibrary.Table.StreamSend(_handle, &note->Bytes, 1, QUIC_SEND_FLAGS.NONE, note)))
            {
                return sent.Task;
            }
        }
        context.Free();
        NativeMemory.Free(block);
        return Task.FromResult(false);
    }

    /// <summary>Tells the other side that nothing more comes. It can still answer.</summary>
    public unsafe void EndWriting()
    {
        lock (_gate)
        {
            if (_handle is not null && !_hasEnded)
            {
                _hasEnded = true;
                QuicLibrary.Table.StreamShutdown(_handle, QUIC_STREAM_SHUTDOWN_FLAGS.GRACEFUL, 0);
            }
        }
    }

    /// <summary>Breaks off both ways at once. What waits for the other side ends with an error.</summary>
    public unsafe void Abort()
    {
        lock (_gate)
        {
            _hasEnded = true;
            if (_handle is not null)
            {
                QuicLibrary.Table.StreamShutdown(_handle, QUIC_STREAM_SHUTDOWN_FLAGS.ABORT, 0);
            }
        }
    }

    protected override unsafe void Dispose(bool disposing)
    {
        if (disposing && Interlocked.Exchange(ref _isDisposed, 1) == 0)
        {
            EndWriting();  // What was written still arrives
            lock (_gate)
            {
                if (_handle is not null)
                {
                    QuicLibrary.Table.StreamShutdown(_handle, QUIC_STREAM_SHUTDOWN_FLAGS.ABORT_RECEIVE, 0);
                }
            }
            _received.Reader.Complete();
        }
        base.Dispose(disposing);
    }

    [StructLayout(LayoutKind.Sequential)]
    private unsafe struct SendNote
    {
        public nint Sent;
        public QUIC_BUFFER Bytes;
    }

    [UnmanagedCallersOnly(CallConvs = [typeof(CallConvCdecl)])]
    private static unsafe int OnEvent(QUIC_HANDLE* handle, void* context, QUIC_STREAM_EVENT* what)
    {
        try
        {
            return ((QuicByteStream)GCHandle.FromIntPtr((nint)context).Target!).Handle(handle, what);
        }
        catch (Exception)
        {
            return MsQuic.QUIC_STATUS_INTERNAL_ERROR;  // Nothing of ours may leave a call that comes from the library
        }
    }

    private unsafe int Handle(QUIC_HANDLE* handle, QUIC_STREAM_EVENT* what)
    {
        switch (what->Type)
        {
            case QUIC_STREAM_EVENT_TYPE.START_COMPLETE:
                if (MsQuic.StatusSucceeded(what->START_COMPLETE.Status))
                {
                    _started.TrySetResult();
                }
                else
                {
                    _started.TrySetException(new IOException("The connection is over."));
                }
                break;

            case QUIC_STREAM_EVENT_TYPE.RECEIVE:
                return Take(ref what->RECEIVE);

            case QUIC_STREAM_EVENT_TYPE.SEND_COMPLETE:
                var note = (SendNote*)what->SEND_COMPLETE.ClientContext;
                var sent = GCHandle.FromIntPtr(note->Sent);
                ((TaskCompletionSource<bool>)sent.Target!).TrySetResult(what->SEND_COMPLETE.Canceled == 0);
                sent.Free();
                NativeMemory.Free(note);
                break;

            case QUIC_STREAM_EVENT_TYPE.PEER_SEND_SHUTDOWN:
                EndReceiving(null);
                break;

            case QUIC_STREAM_EVENT_TYPE.PEER_SEND_ABORTED:
                EndReceiving("The other side broke off.");
                break;

            case QUIC_STREAM_EVENT_TYPE.SHUTDOWN_COMPLETE:
                _started.TrySetException(new IOException("The connection is over."));
                EndReceiving("The connection is over.");
                lock (_gate)
                {
                    _handle = null;
                }
                QuicLibrary.Table.StreamClose(handle);
                GCHandle.FromIntPtr(Self).Free();
                break;
        }
        return MsQuic.QUIC_STATUS_SUCCESS;
    }

    /// <summary>What has arrived can still be read. A fault given to the pipe itself would throw that away: often it is why the other side hung up.</summary>
    private void EndReceiving(string? fault)
    {
        if (!_isAllHere)
        {
            _isAllHere = true;
            _fault = fault is null ? null : new IOException(fault);
            _received.Writer.Complete();
        }
    }

    private unsafe int Take(ref QUIC_STREAM_EVENT._Anonymous_e__Union._RECEIVE_e__Struct arrived)
    {
        for (var i = 0; i < arrived.BufferCount; ++i)
        {
            System.Buffers.BuffersExtensions.Write(_received.Writer, arrived.Buffers[i].Span);
        }
        bool isHeld;
        lock (_gate)
        {
            _unread += (long)arrived.TotalBufferLength;
            isHeld = _unread > MostUnread;
            if (isHeld)
            {
                _held = arrived.TotalBufferLength;  // The library brings no more until it hears of these
            }
        }
        _ = _received.Writer.FlushAsync().AsTask();  // Done at once: this pipe has no limit of its own
        return isHeld ? MsQuic.QUIC_STATUS_PENDING : MsQuic.QUIC_STATUS_SUCCESS;
    }

    public override bool CanRead => true;
    public override bool CanWrite => true;
    public override bool CanSeek => false;
    public override long Length => throw new NotSupportedException();
    public override long Position { get => throw new NotSupportedException(); set => throw new NotSupportedException(); }
    public override void Flush() { }
    public override Task FlushAsync(CancellationToken cancellationToken) => Task.CompletedTask;
    public override int Read(byte[] buffer, int offset, int count) => ReadAsync(buffer.AsMemory(offset, count)).AsTask().GetAwaiter().GetResult();
    public override Task<int> ReadAsync(byte[] buffer, int offset, int count, CancellationToken cancellationToken) => ReadAsync(buffer.AsMemory(offset, count), cancellationToken).AsTask();
    public override void Write(byte[] buffer, int offset, int count) => WriteAsync(buffer.AsMemory(offset, count)).AsTask().GetAwaiter().GetResult();
    public override Task WriteAsync(byte[] buffer, int offset, int count, CancellationToken cancellationToken) => WriteAsync(buffer.AsMemory(offset, count), cancellationToken).AsTask();
    public override long Seek(long offset, SeekOrigin origin) => throw new NotSupportedException();
    public override void SetLength(long value) => throw new NotSupportedException();
}
