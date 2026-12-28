using System.Net.Sockets;

namespace Phylum.Fleets;

/// <summary>What comes in at one socket goes out at the other, both ways, until both have ended.</summary>
internal static class SocketPump
{
    public static async Task RunAsync(Socket one, Socket other, CancellationToken cancellation)
    {
        await using NetworkStream here = new(one, ownsSocket: true), there = new(other, ownsSocket: true);
        using var broken = CancellationTokenSource.CreateLinkedTokenSource(cancellation);
        await using var breaking = broken.Token.Register(() =>
        {
            one.Close();
            other.Close();
        });
        await Task.WhenAll(CopyAsync(here, there, other), CopyAsync(there, here, one));

        async Task CopyAsync(NetworkStream from, NetworkStream to, Socket end)
        {
            try
            {
                await from.CopyToAsync(to, broken.Token);
                end.Shutdown(SocketShutdown.Send);
            }
            catch (Exception fault) when (fault is IOException or SocketException or OperationCanceledException or ObjectDisposedException)
            {
                await broken.CancelAsync();  // One way is gone, so the other is of no use
            }
        }
    }
}
