using Avalonia.Media.Imaging;
using CommunityToolkit.Mvvm.ComponentModel;

namespace Phylum.Launcher.Desktop.Multiplayer;

/// <summary>One server as the list shows it. The host sees the same as a preview.</summary>
internal sealed partial class ServerRowViewModel : ObservableObject
{
    [ObservableProperty]
    public required partial string Name { get; set; }

    [ObservableProperty]
    public partial string Description { get; set; } = "";

    [ObservableProperty]
    public partial Bitmap? Icon { get; set; }

    public required string Players { get; init; }

    public required string Entry { get; init; }

    public required string Version { get; init; }

    /// <summary>Measured by our own launcher, never told by the server.</summary>
    public string? Delay { get; init; }
}
