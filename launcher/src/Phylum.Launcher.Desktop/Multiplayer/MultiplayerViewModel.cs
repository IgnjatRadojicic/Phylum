using CommunityToolkit.Mvvm.ComponentModel;
using Phylum.Launcher.Desktop.Shell;

namespace Phylum.Launcher.Desktop.Multiplayer;

/// <summary>The servers with accounts that the player has added.</summary>
internal sealed class MultiplayerViewModel(JoinViewModel join, ServersViewModel servers) : ObservableObject, IPage
{
    public string Title => "Multiplayer";

    public JoinViewModel Join { get; } = join;

    public ServersViewModel Servers { get; } = servers;
}
