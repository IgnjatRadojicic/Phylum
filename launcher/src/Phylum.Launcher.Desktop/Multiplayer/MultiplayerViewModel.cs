using System.Collections.ObjectModel;
using CommunityToolkit.Mvvm.ComponentModel;
using CommunityToolkit.Mvvm.Input;
using Phylum.Launcher.Desktop.Shell;

namespace Phylum.Launcher.Desktop.Multiplayer;

/// <summary>Only the card of the player's own server works yet. Everything else waits for the connection between launchers.</summary>
internal sealed partial class MultiplayerViewModel(HostViewModel host) : ObservableObject, IPage
{
    public string Title => "Multiplayer";

    public HostViewModel Host { get; } = host;

    /// <summary>Empty until launchers can ask servers for their card.</summary>
    public ObservableCollection<ServerRowViewModel> Servers { get; } = [];

    /// <summary>Whether the player's own server is shown instead of the list.</summary>
    [ObservableProperty]
    public partial bool IsHosting { get; private set; }

    [RelayCommand]
    private async Task OpenHost()
    {
        await Host.LoadAsync();
        IsHosting = true;
    }

    [RelayCommand]
    private void CloseHost() => IsHosting = false;
}
