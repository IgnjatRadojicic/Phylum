using Avalonia.Controls;
using Avalonia.Interactivity;

namespace Phylum.Launcher.Desktop.Shell;

internal sealed partial class MainWindow : Window
{
    public MainWindow() => InitializeComponent();

    protected override void OnLoaded(RoutedEventArgs e)
    {
        base.OnLoaded(e);
        (DataContext as MainViewModel)?.LoadCommand.Execute(null);
    }
}
