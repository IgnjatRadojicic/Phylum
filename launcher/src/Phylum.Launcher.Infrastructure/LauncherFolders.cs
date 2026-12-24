namespace Phylum.Launcher.Infrastructure;

/// <param name="Data">Where the launcher keeps its own files.</param>
/// <param name="Server">The game server's folder, with its data and accounts.</param>
public sealed record LauncherFolders(string Data, string Server)
{
    /// <summary>Where the server keeps its accounts, one file each.</summary>
    public string Saves => Path.Combine(Server, "storage", "user");

    /// <summary>What the server reads of the game.</summary>
    public string ServerData => Path.Combine(Server, "data", "serverdata");
}
