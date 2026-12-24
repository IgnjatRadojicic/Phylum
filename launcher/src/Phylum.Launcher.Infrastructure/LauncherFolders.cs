namespace Phylum.Launcher.Infrastructure;

/// <param name="Data">Where the launcher keeps its own files.</param>
/// <param name="Server">The folder the game server works in, with its data and accounts.</param>
/// <param name="Programs">What came with the launcher: the server in "server", our helper for the game in "game".</param>
public sealed record LauncherFolders(string Data, string Server, string Programs)
{
    /// <summary>Where the server keeps its accounts, one file each.</summary>
    public string Saves => Path.Combine(Server, "storage", "user");

    /// <summary>What the server reads of the game.</summary>
    public string ServerData => Path.Combine(Server, "data", "serverdata");

    public string Logs => Path.Combine(Data, "logs");
}
