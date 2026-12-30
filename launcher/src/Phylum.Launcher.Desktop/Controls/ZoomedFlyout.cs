using Avalonia.Controls;

namespace Phylum.Launcher.Desktop.Controls;

/// <summary>A flyout that grows with the window like the page it belongs to. An ordinary one keeps its size.</summary>
internal sealed class ZoomedFlyout : Flyout
{
    public ZoomedFlyout() => Popup.InheritsTransform = true;
}
