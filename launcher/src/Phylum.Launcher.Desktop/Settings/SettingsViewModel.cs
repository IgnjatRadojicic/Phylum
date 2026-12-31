using CommunityToolkit.Mvvm.ComponentModel;
using CommunityToolkit.Mvvm.Input;
using Phylum.Launcher.Application.Logs;
using Phylum.Launcher.Application.Settings;
using Phylum.Launcher.Desktop.Services;
using Phylum.Launcher.Desktop.Setup;
using Phylum.Launcher.Desktop.Shell;
using Phylum.Launcher.Desktop.Updates;
using Phylum.Launcher.Infrastructure;

namespace Phylum.Launcher.Desktop.Settings;

internal sealed partial class SettingsViewModel(LauncherFolders folders, ISettingsStore settings, SetupViewModel setup, UpdatesViewModel updates, ILogPack logs, IFilePicker files)
    : ObservableObject, IPage
{
    public string Title => "Settings";

    public SetupViewModel Setup { get; } = setup;

    public UpdatesViewModel Updates { get; } = updates;

    public string DataFolder => folders.Data;

    [ObservableProperty]
    public partial bool IsAnimated { get; set; } = true;

    /// <summary>Below the logs, once they are saved.</summary>
    [ObservableProperty]
    public partial string? LogsMessage { get; private set; }

    public async Task LoadAsync() => IsAnimated = (await settings.LoadAsync(CancellationToken.None)).IsAnimated;

    /// <summary>Remembers the check box as it stands after the click.</summary>
    [RelayCommand]
    private Task Remember() => settings.ChangeAsync(known => known with { IsAnimated = IsAnimated }, CancellationToken.None);

    [RelayCommand]
    private async Task SaveLogs()
    {
        await using var target = await files.SaveLogsAsync();
        if (target is not null)
        {
            await logs.WriteAsync(target, CancellationToken.None);
            LogsMessage = "The logs are saved. Attach the file to your bug report.";
        }
    }
}
