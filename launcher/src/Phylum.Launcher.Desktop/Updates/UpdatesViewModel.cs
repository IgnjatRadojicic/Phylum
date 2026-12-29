using CommunityToolkit.Mvvm.ComponentModel;
using CommunityToolkit.Mvvm.Input;
using Phylum.Launcher.Application.Updates;

namespace Phylum.Launcher.Desktop.Updates;

/// <summary>Looks for a new version at the start, and offers it once it is downloaded.</summary>
internal sealed partial class UpdatesViewModel(IUpdater updater) : ObservableObject
{
    [ObservableProperty]
    public partial string Status { get; private set; } = updater.IsPossible ? "" : "Only an installed launcher can update itself";

    /// <summary>A newer version waits for a restart.</summary>
    [ObservableProperty]
    public partial bool IsReady { get; private set; }

    /// <summary>A restart would end the server in the middle of a game.</summary>
    [ObservableProperty]
    [NotifyCanExecuteChangedFor(nameof(RestartCommand))]
    public partial bool IsLocked { get; set; }

    [RelayCommand(CanExecute = nameof(CanCheck))]
    public async Task CheckAsync()
    {
        if (!updater.IsPossible)
        {
            return;
        }
        Status = "Looking for a new version";
        try
        {
            var version = await updater.DownloadAsync(new Progress<double>(part => Status = $"Downloading a new version, {part:0%}"), CancellationToken.None);
            IsReady = version is not null;
            Status = version is null ? "This is the newest version" : $"Version {version} is ready. It will be used from the next start on";
        }
        catch (UpdateException fault) when (fault.IsForeign)
        {
            Status = "There is a new version, but it is not signed by Phylum, so it was not installed. Please tell us on GitHub";
        }
        catch (UpdateException)
        {
            // Playing works without a connection, so this is no reason for a warning
            Status = "Could not look for a new version. Is there an internet connection?";
        }
    }

    [RelayCommand(CanExecute = nameof(CanRestart))]
    private void Restart() => updater.Restart();

    private bool CanCheck() => updater.IsPossible;

    private bool CanRestart() => !IsLocked;
}
