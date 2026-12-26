namespace Phylum.Launcher.Application.Playing;

/// <summary>How many a server takes, besides its host. Every guest costs the host's line something, so a home takes fewer than a rented computer.</summary>
public sealed record ServerSize
{
    /// <summary>Each guest has an address of their own on the server's computer, 127.0.0.2 and up.</summary>
    public const int Most = 200;

    /// <summary>One party, with the host.</summary>
    public static readonly ServerSize Home = new(3);

    public ServerSize(int guests)
    {
        ArgumentOutOfRangeException.ThrowIfLessThan(guests, 1);
        ArgumentOutOfRangeException.ThrowIfGreaterThan(guests, Most);
        Guests = guests;
    }

    public int Guests { get; }

    /// <summary>So many levels can run at once: enough even if everybody plays alone.</summary>
    public int Levels => Guests + 1;
}
