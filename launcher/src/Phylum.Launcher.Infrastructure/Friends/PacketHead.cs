using Phylum.Launcher.Application.Playing;

namespace Phylum.Launcher.Infrastructure.Friends;

/// <summary>Goes before each packet between the launchers.</summary>
/// <param name="Port">Which of the server's ports it is for, by its place in <see cref="PortsOf"/>. Not by its number: a friend must not reach any other.</param>
/// <param name="Flow">Tells the game's own ports apart: it takes a new one for each level.</param>
internal readonly record struct PacketHead(byte Port, byte Flow)
{
    public const int Length = 2;

    /// <summary>
    /// The game first tries packets of 1492 bytes, then of 1200, both with their headers. Only the second fits at any time,
    /// so the first is never let through: it would work until the network changes.
    /// </summary>
    public const int LargestPacket = 1172;

    /// <summary>What the largest server has. A host could tell us any number of ports to open, and a head can name no more than 255.</summary>
    public static readonly int MostLevels = new ServerSize(ServerSize.Most).Levels;

    /// <summary>First the one for measuring, then the levels'. Both launchers count them in this order.</summary>
    public static IReadOnlyList<int> PortsOf(ServerPorts ports) => [ports.Quality, .. ports.Levels];

    public static bool TryRead(ReadOnlySpan<byte> packet, int ports, out PacketHead head)
    {
        head = packet.Length >= Length ? new PacketHead(packet[0], packet[1]) : default;
        return packet.Length > Length && head.Port < ports;
    }
}
