using System.Net.Sockets;

namespace Phylum.Launcher.Application.Playing;

/// <summary>
/// One guest's way into the game server, wherever that runs. The server sees them under an address that only they have, and ties a level's
/// traffic to the sign-in by that.
/// </summary>
public interface IGuestLine : IAsyncDisposable
{
    /// <summary>A connection to one of the server's ports (<see cref="ServerPorts.Connections"/>).</summary>
    /// <exception cref="IOException">The server does not take it.</exception>
    /// <exception cref="SocketException"/>
    Task<Socket> ConnectAsync(int port, CancellationToken cancellation);

    /// <summary>A packet that may get lost.</summary>
    /// <param name="port">By its place among the server's ports for packets.</param>
    /// <param name="flow">Tells the game's own ports apart.</param>
    void Send(byte port, byte flow, ReadOnlySpan<byte> packet);

    /// <summary>Hears what the server sends back, from any thread.</summary>
    PacketHandler? Received { get; set; }
}

public delegate void PacketHandler(byte port, byte flow, ReadOnlySpan<byte> packet);
