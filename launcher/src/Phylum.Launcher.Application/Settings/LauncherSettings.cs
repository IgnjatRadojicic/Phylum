namespace Phylum.Launcher.Application.Settings;

/// <summary>What the launcher remembers about this computer. Nothing in here is lost for good if it goes missing.</summary>
/// <param name="IsAnimated">Whether the cells on the Singleplayer page drift.</param>
/// <param name="HasNewItems">Whether the game gets the file for the server's new items. It goes into the game's folder, so only if the player asks for it.</param>
public sealed record LauncherSettings(string? GameFolder = null, bool IsAnimated = true, bool HasNewItems = false);
