namespace Phylum.Launcher.Domain.Games;

/// <summary>A Darkspore that is on this computer.</summary>
/// <param name="Folder">The folder that holds DarksporeBin and Data.</param>
/// <param name="Version">As the game states it, such as 5.3.0.103 for the Steam demo.</param>
public sealed record GameInstallation(string Folder, string Version);
