namespace Phylum.Launcher.Infrastructure.Friends;

/// <summary>What a packet of the game is for. Each kind has a port of its own at the server.</summary>
internal enum PacketKind : byte
{
    Level = 0,
    Quality = 1,
}

/// <summary>Goes before each packet between the launchers. <paramref name="Flow"/> tells the game's own ports apart: it takes a new one for each level.</summary>
internal readonly record struct PacketHead(PacketKind Kind, byte Flow)
{
    public const int Length = 2;

    /// <summary>
    /// The game first tries packets of 1492 bytes, then of 1200, both with their headers. Only the second fits at any time,
    /// so the first is never let through: it would work until the network changes.
    /// </summary>
    public const int LargestPacket = 1172;

    public static bool TryRead(ReadOnlySpan<byte> packet, out PacketHead head)
    {
        head = packet.Length >= Length ? new PacketHead((PacketKind)packet[0], packet[1]) : default;
        return packet.Length > Length && Enum.IsDefined(head.Kind);
    }
}
