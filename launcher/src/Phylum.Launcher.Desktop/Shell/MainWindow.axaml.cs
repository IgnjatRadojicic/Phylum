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

    /// <summary>
    /// The server belongs to the launcher, so while the game runs only the window goes away. The launcher itself ends
    /// once the game is closed and everything is saved.
    /// </summary>
    protected override void OnClosing(WindowClosingEventArgs e)
    {
        base.OnClosing(e);
        if (e.CloseReason != WindowCloseReason.OSShutdown && DataContext is MainViewModel { Play: var play }
            && play.PlayCommand.ExecutionTask is { IsCompleted: false } game)
        {
            e.Cancel = true;
            Hide();
            _ = CloseAfterAsync(game);
        }

        async Task CloseAfterAsync(Task game)
        {
            await game.ConfigureAwait(ConfigureAwaitOptions.ContinueOnCapturedContext | ConfigureAwaitOptions.SuppressThrowing);
            if (play.IsProblem || game.IsFaulted)
            {
                Show();  // The player has to see it
            }
            else
            {
                Close();
            }
        }
    }
}
