using System.Net;
using System.Net.Sockets;

namespace Phylum.Launcher.Infrastructure.Friends;

/// <summary>What counts as one home, for limits. With IPv6 a home has not one address but the whole second half of them.</summary>
internal static class Homes
{
    public static string Of(IPAddress address)
    {
        var plain = address.IsIPv4MappedToIPv6 ? address.MapToIPv4() : address;
        return plain.AddressFamily == AddressFamily.InterNetworkV6 ? Convert.ToHexString(plain.GetAddressBytes().AsSpan(..8)) : plain.ToString();
    }
}
