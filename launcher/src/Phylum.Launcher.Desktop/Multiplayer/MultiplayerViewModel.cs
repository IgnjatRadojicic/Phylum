using CommunityToolkit.Mvvm.ComponentModel;
using CommunityToolkit.Mvvm.Input;
using Phylum.Launcher.Desktop.Shell;

namespace Phylum.Launcher.Desktop.Multiplayer;

/// <summary>Playing with others: on a server with accounts, on a friend's or on one's own.</summary>
internal sealed partial class MultiplayerViewModel(HostViewModel host, JoinViewModel join, ServersViewModel servers) : ObservableObject, IPage
{
    public string Title => "Multiplayer";

    public HostViewModel Host { get; } = host;

    public JoinViewModel Join { get; } = join;

    public ServersViewModel Servers { get; } = servers;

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
