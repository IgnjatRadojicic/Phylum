using Avalonia.Controls;
using Avalonia.Interactivity;
using Avalonia.Threading;

namespace Phylum.Launcher.Desktop.Play;

internal sealed partial class PlayView : UserControl
{
    public PlayView() => InitializeComponent();

    /// <summary>Not at once: the button that was clicked runs its command only after this.</summary>
    private void CloseProfiles(object? sender, RoutedEventArgs e) => Dispatcher.UIThread.Post(() => Player.Flyout?.Hide());
}
