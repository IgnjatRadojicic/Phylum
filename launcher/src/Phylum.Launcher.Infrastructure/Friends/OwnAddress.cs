using System.Net;
using System.Net.Sockets;
using Phylum.Launcher.Application.Friends;

namespace Phylum.Launcher.Infrastructure.Friends;

/// <summary>For a computer that stands on the internet itself: there is no router to ask.</summary>
/// <param name="name">Its address or domain, or null to ask what the internet sees.</param>
internal sealed class OwnAddress(string? name, PublicAddress publicAddress) : IRouter
{
    public async Task<RouterDoor> OpenAsync(int port, CancellationToken cancellation)
    {
        var address = name is null ? await publicAddress.FindAsync(cancellation) : await LookUpAsync(name, cancellation);
        return new RouterDoor(address is null ? RouterAnswer.ByHand : RouterAnswer.Open, address is null ? null : new IPEndPoint(address, port), null);
    }

    private static async Task<IPAddress?> LookUpAsync(string name, CancellationToken cancellation)
    {
        try
        {
            return (await Dns.GetHostAddressesAsync(name, AddressFamily.InterNetwork, cancellation)).FirstOrDefault();
        }
        catch (SocketException)
        {
            return null;  // The one who asked tells so
        }
    }
}
