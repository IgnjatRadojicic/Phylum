using System.Net;
using System.Net.Sockets;
using Microsoft.Quic;

namespace Phylum.Launcher.Quic;

/// <summary>Between .NET's addresses and the library's.</summary>
internal static unsafe class QuicAddress
{
    public static QuicAddr Of(IPEndPoint place)
    {
        var result = new QuicAddr();
        if (place.AddressFamily == AddressFamily.InterNetworkV6)
        {
            result.Family = MsQuic.QUIC_ADDRESS_FAMILY_INET6;
            result.Ipv6.sin6_port = (ushort)IPAddress.HostToNetworkOrder((short)place.Port);
            place.Address.TryWriteBytes(new Span<byte>(result.Ipv6.sin6_addr, 16), out _);
            result.Ipv6.sin6_scope_id = (uint)place.Address.ScopeId;
        }
        else
        {
            result.Family = MsQuic.QUIC_ADDRESS_FAMILY_INET;
            result.Ipv4.sin_port = (ushort)IPAddress.HostToNetworkOrder((short)place.Port);
            place.Address.TryWriteBytes(new Span<byte>(result.Ipv4.sin_addr, 4), out _);
        }
        return result;
    }

    /// <summary>An IPv4 address stays one, also when it came in on a port for both kinds.</summary>
    public static IPEndPoint Read(QuicAddr* place)
    {
        if (place->Family == MsQuic.QUIC_ADDRESS_FAMILY_INET6)
        {
            var address = new IPAddress(new ReadOnlySpan<byte>(place->Ipv6.sin6_addr, 16));
            return new IPEndPoint(address.IsIPv4MappedToIPv6 ? address.MapToIPv4() : address, (ushort)IPAddress.NetworkToHostOrder((short)place->Ipv6.sin6_port));
        }
        return new IPEndPoint(new IPAddress(new ReadOnlySpan<byte>(place->Ipv4.sin_addr, 4)), (ushort)IPAddress.NetworkToHostOrder((short)place->Ipv4.sin_port));
    }
}
