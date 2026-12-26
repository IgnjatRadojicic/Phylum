using System.Net;
using System.Net.Sockets;

namespace Phylum.Launcher.Domain.Friends;

/// <summary>From where a place in a code can be reached.</summary>
public enum Way
{
    Internet,

    /// <summary>Only by friends in the same home.</summary>
    Home,

    /// <summary>Only by friends in the same network of a tool such as Tailscale.</summary>
    Tool,
}

public static class Ways
{
    public static Way Of(IPEndPoint place)
    {
        var address = place.Address.IsIPv4MappedToIPv6 ? place.Address.MapToIPv4() : place.Address;
        if (address.AddressFamily != AddressFamily.InterNetwork)
        {
            return address.IsIPv6UniqueLocal || address.IsIPv6LinkLocal || IPAddress.IsLoopback(address) ? Way.Home : Way.Internet;
        }
        return address.GetAddressBytes() switch
        {
            [100, >= 64 and <= 127, ..] => Way.Tool,
            [10 or 127, ..] or [172, >= 16 and <= 31, ..] or [192, 168, ..] or [169, 254, ..] => Way.Home,
            _ => Way.Internet,
        };
    }
}
