namespace Phylum.Launcher.Application.Settings;

/// <summary>What the launcher remembers about this computer. Nothing in here is lost for good if it goes missing.</summary>
public sealed record LauncherSettings(string? GameFolder = null);
