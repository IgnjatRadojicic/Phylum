namespace Phylum.Launcher.Application.Friends;

/// <summary>The UDP port that friends come in by.</summary>
/// <param name="IsFixed">Whether no other will do, such as on a rented server, whose firewall lets only this one through.</param>
public sealed record DoorPort(int Number, bool IsFixed)
{
    /// <summary>The same each time, so that a port opened by hand stays right. If it is taken, any other does.</summary>
    public static readonly DoorPort Home = new(42200, IsFixed: false);
}
