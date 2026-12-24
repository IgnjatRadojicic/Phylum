namespace Phylum.Launcher.Infrastructure;

/// <param name="Data">Where the launcher keeps its own files.</param>
/// <param name="Saves">Where the game server keeps its accounts, one file each.</param>
public sealed record LauncherFolders(string Data, string Saves);
