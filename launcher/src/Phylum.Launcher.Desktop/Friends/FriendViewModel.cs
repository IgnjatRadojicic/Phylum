using Avalonia.Media.Imaging;
using CommunityToolkit.Mvvm.ComponentModel;
using CommunityToolkit.Mvvm.Input;
using Phylum.Launcher.Desktop.Multiplayer;
using Phylum.Launcher.Domain.Friends;

namespace Phylum.Launcher.Desktop.Friends;

/// <summary>One friend in the list.</summary>
internal sealed partial class FriendViewModel(FriendEntry friend, Bitmap? image, JoinViewModel join, Func<FriendEntry, Task> remove) : ObservableObject
{
    public FriendEntry Friend => friend;

    public JoinTarget Target { get; } = JoinTarget.Of(friend);

    public string Name => friend.Name.Value;

    public Bitmap? Image => image;

    public JoinViewModel Join => join;

    /// <summary>Whether their server is open and can be reached. Null until we have looked. More than that nobody can tell us.</summary>
    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(Status), nameof(CanBeJoined))]
    public partial bool? IsOpen { get; set; }

    public string Status => IsOpen switch
    {
        null => "Looking for their server",
        true => "Server open",
        false => "Server closed, or not reachable",
    };

    public bool CanBeJoined => IsOpen is true;

    /// <summary>Asking once more, because both need a code to become friends again.</summary>
    [ObservableProperty]
    public partial bool IsRemoving { get; private set; }

    [RelayCommand]
    private void AskToRemove() => IsRemoving = true;

    [RelayCommand]
    private void Keep() => IsRemoving = false;

    [RelayCommand]
    private Task Remove() => remove(friend);
}
