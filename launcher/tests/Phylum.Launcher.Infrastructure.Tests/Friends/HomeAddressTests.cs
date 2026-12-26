using System.Net;
using Phylum.Launcher.Infrastructure.Friends;

namespace Phylum.Launcher.Infrastructure.Tests.Friends;

public sealed class HomeAddressTests
{
    [Fact]
    public void A_private_network_tool_comes_before_the_networks_of_containers()
    {
        (IPAddress, bool)[] all = [(IPAddress.Parse("172.17.0.1"), false), (IPAddress.Parse("172.18.0.1"), false), (IPAddress.Parse("169.254.3.4"), false),
            (IPAddress.IPv6Loopback, false), (IPAddress.Parse("100.70.1.2"), false), (IPAddress.Parse("192.168.1.5"), true)];

        Assert.Equal(["192.168.1.5", "100.70.1.2", "172.17.0.1", "172.18.0.1"], FriendDoor.InOrder(all).Select(address => address.ToString()));
    }
}
