using Avalonia.Media.Imaging;
using CommunityToolkit.Mvvm.Input;
using Phylum.Launcher.Application.Friends;

namespace Phylum.Launcher.Desktop.Multiplayer;

/// <summary>A friend on the player's server.</summary>
internal sealed partial class VisitorViewModel(Visitor visitor, Bitmap? image, Func<Task> sendHome)
{
    public string Name => visitor.Name.Value;

    public Bitmap? Image => image;

    [RelayCommand]
    private Task SendHome() => sendHome();
}
