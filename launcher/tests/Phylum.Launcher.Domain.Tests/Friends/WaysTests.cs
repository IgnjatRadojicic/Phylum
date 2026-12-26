using System.Net;
using Phylum.Launcher.Domain.Friends;

namespace Phylum.Launcher.Domain.Tests.Friends;

public class WaysTests
{
    [Theory]
    [InlineData("84.112.9.31", Way.Internet)]
    [InlineData("100.63.0.1", Way.Internet)]
    [InlineData("2001:db8::1", Way.Internet)]
    [InlineData("100.75.21.75", Way.Tool)]
    [InlineData("192.168.1.140", Way.Home)]
    [InlineData("10.0.0.2", Way.Home)]
    [InlineData("172.20.10.3", Way.Home)]
    [InlineData("127.0.0.1", Way.Home)]
    [InlineData("fd00::1", Way.Home)]
    public void Tells_who_can_reach_a_place(string address, Way expected) =>
        Assert.Equal(expected, Ways.Of(new IPEndPoint(IPAddress.Parse(address), 42200)));
}
