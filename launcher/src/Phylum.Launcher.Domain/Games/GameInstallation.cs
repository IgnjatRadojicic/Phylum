namespace Phylum.Launcher.Domain.Games;

/// <summary>A Darkspore that is on this computer.</summary>
/// <param name="Folder">The folder that holds DarksporeBin and Data.</param>
/// <param name="Version">As the game states it, such as 5.3.0.103 for the Steam demo.</param>
public sealed record GameInstallation(string Folder, string Version)
{
    private static readonly System.Version FromSteam = new(5, 3, 0, 103);

    /// <summary>
    /// Whether EA made it after the one from Steam. Phylum cannot play with it, because our server and our helper know only that one. But it
    /// has the looks of the new items.
    /// </summary>
    public bool IsLater => System.Version.TryParse(Version, out var own) && own > FromSteam;
}
