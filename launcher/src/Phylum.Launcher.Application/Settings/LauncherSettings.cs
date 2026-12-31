namespace Phylum.Launcher.Application.Settings;

/// <summary>What the launcher remembers about this computer. Nothing in here is lost for good if it goes missing.</summary>
/// <param name="IsAnimated">Whether the cells on the Singleplayer page drift.</param>
/// <param name="HasNewItems">Whether the game gets the file for the server's new items.</param>
public sealed record LauncherSettings(string? GameFolder = null, bool IsAnimated = true, bool HasNewItems = true);
