namespace Phylum.Launcher.Application.Settings;

/// <summary>Keeps the settings between two starts of the launcher.</summary>
public interface ISettingsStore
{
    /// <summary>The defaults if nothing usable is stored.</summary>
    Task<LauncherSettings> LoadAsync(CancellationToken cancellation);

    /// <summary>Changes what is stored, one caller after the other, so that nobody writes over another's setting.</summary>
    Task ChangeAsync(Func<LauncherSettings, LauncherSettings> change, CancellationToken cancellation);
}
