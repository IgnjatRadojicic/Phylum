using System.Collections.ObjectModel;
using CommunityToolkit.Mvvm.ComponentModel;
using Phylum.Launcher.Desktop.Shell;

namespace Phylum.Launcher.Desktop.Multiplayer;

/// <summary>Servers that are open to more than friends. They come later.</summary>
internal sealed class MultiplayerViewModel : ObservableObject, IPage
{
    public string Title => "Multiplayer";

    /// <summary>Empty until launchers can ask servers for their card.</summary>
    public ObservableCollection<ServerRowViewModel> Servers { get; } = [];
}
