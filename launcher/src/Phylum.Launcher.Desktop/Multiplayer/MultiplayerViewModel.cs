using CommunityToolkit.Mvvm.ComponentModel;
using Phylum.Launcher.Desktop.Shell;

namespace Phylum.Launcher.Desktop.Multiplayer;

/// <summary>The servers with accounts that the player has added.</summary>
internal sealed class MultiplayerViewModel : ObservableObject, IPage
{
    public MultiplayerViewModel(JoinViewModel join, ServersViewModel servers)
    {
        (Join, Servers) = (join, servers);
        join.PropertyChanged += (_, change) =>
        {
            if (change.PropertyName is nameof(JoinViewModel.Notice) or nameof(JoinViewModel.Target))
            {
                OnPropertyChanged(nameof(HasNotice));
            }
        };
    }

    public string Title => "Multiplayer";

    public JoinViewModel Join { get; }

    public ServersViewModel Servers { get; }

    /// <summary>What is said about a friend stands under Friends.</summary>
    public bool HasNotice => Join.Notice is not null && Join.Target.IsServer;
}
