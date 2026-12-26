using System.Net;
using Phylum.Launcher.Domain.Friends;
using Phylum.Launcher.Infrastructure.Friends;

namespace Phylum.Launcher.Infrastructure.Tests.Friends;

public sealed class HomeAddressTests
{
    [Fact]
    public void A_private_network_tool_comes_before_the_networks_of_containers()
    {
        (IPAddress, bool)[] all = [(IPAddress.Parse("172.17.0.1"), false), (IPAddress.Parse("172.18.0.1"), false), (IPAddress.Parse("169.254.3.4"), false),
            (IPAddress.IPv6Loopback, false), (IPAddress.Parse("100.70.1.2"), false), (IPAddress.Parse("192.168.1.5"), true)];

        Assert.Equal(["192.168.1.5", "100.70.1.2", "172.17.0.1", "172.18.0.1"], FriendDoor.InOrder(all, outward: null).Select(address => address.ToString()));
    }

    [Fact]
    public void A_private_network_tool_is_in_the_code_of_a_computer_with_many_addresses_at_home()
    {
        (IPAddress, bool)[] all = [(IPAddress.Parse("192.168.1.5"), true), (IPAddress.Parse("192.168.1.6"), true), (IPAddress.Parse("192.168.1.7"), true), (IPAddress.Parse("100.70.1.2"), false)];

        var order = FriendDoor.InOrder(all, outward: IPAddress.Parse("192.168.1.6")).Select(address => address.ToString()).ToList();

        // One place in the code is the outside one's
        Assert.Contains("100.70.1.2", order.Take(Invitation.MostPlaces - 1));
        Assert.Equal(["192.168.1.6", "100.70.1.2", "192.168.1.5", "192.168.1.7"], order);
    }
}
