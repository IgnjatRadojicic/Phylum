using Avalonia.Controls;
using Avalonia.Interactivity;

namespace Phylum.Launcher.Desktop.Shell;

internal sealed partial class MainWindow : Window
{
    public MainWindow() => InitializeComponent();

    protected override void OnLoaded(RoutedEventArgs e)
    {
        base.OnLoaded(e);
        if (DataContext is MainViewModel main)
        {
            main.ReadyToQuit += Close;
            main.LoadCommand.Execute(null);
        }
    }

    /// <summary>
    /// The server and the connection to a friend belong to the launcher, so while the game runs only the window goes
    /// away. The launcher itself ends once the game is closed and everything is saved. With friends on the server the
    /// window stays: they ask to be let in here.
    /// </summary>
    protected override void OnClosing(WindowClosingEventArgs e)
    {
        base.OnClosing(e);
        if (e.CloseReason == WindowCloseReason.OSShutdown || DataContext is not MainViewModel main)
        {
            return;
        }
        if (main.Multiplayer.Host.Door.IsNeeded)
        {
            e.Cancel = true;
            main.IsAskingToQuit = true;
        }
        else if (RunningGame(main) is { } game)
        {
            if (main.Multiplayer.Join.CanGiveUp)
            {
                main.Multiplayer.Join.JoinCancelCommand.Execute(null);
            }
            e.Cancel = true;
            Hide();
            _ = CloseAfterAsync(main, game);
        }
    }

    private static Task? RunningGame(MainViewModel main) =>
        new[] { main.Play.PlayCommand.ExecutionTask, main.Multiplayer.Join.JoinCommand.ExecutionTask }.FirstOrDefault(task => task is { IsCompleted: false });

    private async Task CloseAfterAsync(MainViewModel main, Task game)
    {
        await game.ConfigureAwait(ConfigureAwaitOptions.ContinueOnCapturedContext | ConfigureAwaitOptions.SuppressThrowing);
        if (main.Play.IsProblem || main.Multiplayer.Join.IsProblem || main.Multiplayer.Join.Loss is not null || game.IsFaulted)
        {
            Show();  // The player has to see it
        }
        else
        {
            Close();
        }
    }
}
