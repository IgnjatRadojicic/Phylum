namespace Phylum.Launcher.Infrastructure;

/// <param name="Data">Where the launcher keeps its own files.</param>
/// <param name="Server">The folder the game server works in, with its data and accounts.</param>
/// <param name="Programs">What came with the launcher: the server in "server", our helper for the game in "game".</param>
public sealed record LauncherFolders(string Data, string Server, string Programs)
{
    /// <summary>Where the server keeps its accounts, one file each.</summary>
    public string Saves => Path.Combine(Server, "storage", "user");

    /// <summary>Where the server keeps the pictures of heroes that were changed in the editor, for all accounts together.</summary>
    public string HeroPictures => Path.Combine(Server, "storage", "creature_png");

    /// <summary>What the server reads of the game.</summary>
    public string ServerData => Path.Combine(Server, "data", "serverdata");

    /// <summary>What the game finds in its Data folder beside its own files, while it runs (client_hook).</summary>
    public string MoreGameData => Path.Combine(Data, "game-data");

    public string Logs => Path.Combine(Data, "logs");
}
