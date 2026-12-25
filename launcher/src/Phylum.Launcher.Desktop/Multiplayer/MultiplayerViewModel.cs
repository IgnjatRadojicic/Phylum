using System.Collections.ObjectModel;
using CommunityToolkit.Mvvm.ComponentModel;
using CommunityToolkit.Mvvm.Input;
using Phylum.Launcher.Desktop.Shell;

namespace Phylum.Launcher.Desktop.Multiplayer;

/// <summary>Playing with others: on a friend's server or on one's own. The list of servers comes later.</summary>
internal sealed partial class MultiplayerViewModel(HostViewModel host, JoinViewModel join) : ObservableObject, IPage
{
    public string Title => "Multiplayer";

    public HostViewModel Host { get; } = host;

    public JoinViewModel Join { get; } = join;

    /// <summary>Empty until launchers can ask servers for their card.</summary>
    public ObservableCollection<ServerRowViewModel> Servers { get; } = [];

    /// <summary>Whether the player's own server is shown instead of the list.</summary>
    [ObservableProperty]
    public partial bool IsHosting { get; private set; }

    [RelayCommand]
    public async Task OpenHostAsync()
    {
        await Host.LoadAsync();
        IsHosting = true;
    }

    [RelayCommand]
    private void CloseHost() => IsHosting = false;
}
