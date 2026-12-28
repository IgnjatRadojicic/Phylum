using System.Net.Sockets;
using Phylum.Launcher.Quic;

namespace Phylum.Launcher.Infrastructure.Friends;

/// <summary>Carries one connection of the game across: what comes in here goes out there, both ways, until both have ended.</summary>
internal static class Pump
{
    public static async Task RunAsync(Socket near, QuicByteStream far, CancellationToken cancellation)
    {
        using var closing = near;  // Also if it is broken already and the next lines throw
        if (near.ProtocolType == ProtocolType.Tcp)  // To a fleet it is a file, which knows no delay
        {
            near.NoDelay = true;
        }
        await using var stream = new NetworkStream(near, ownsSocket: true);
        using var broken = CancellationTokenSource.CreateLinkedTokenSource(cancellation);
        // A write waits until the other side reads, and hears of nothing else. So the stream itself has to break
        await using var breaking = broken.Token.Register(far.Abort);
        await Task.WhenAll(
            CopyAsync(stream, far, far.EndWriting),
            CopyAsync(far, stream, () => near.Shutdown(SocketShutdown.Send)));

        async Task CopyAsync(Stream from, Stream to, Action end)
        {
            try
            {
                await from.CopyToAsync(to, broken.Token);
                end();
            }
            catch (Exception fault) when (fault is IOException or SocketException or OperationCanceledException or ObjectDisposedException)
            {
                await broken.CancelAsync();  // One way is gone, so the other is of no use
            }
        }
    }
}
