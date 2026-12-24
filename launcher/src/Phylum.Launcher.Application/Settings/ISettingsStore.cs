namespace Phylum.Launcher.Application.Settings;

/// <summary>Keeps the settings between two starts of the launcher.</summary>
public interface ISettingsStore
{
    /// <summary>The defaults if nothing usable is stored.</summary>
    Task<LauncherSettings> LoadAsync(CancellationToken cancellation);

    Task SaveAsync(LauncherSettings settings, CancellationToken cancellation);
}
