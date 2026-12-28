using Avalonia;
using Avalonia.Controls;
using Avalonia.Interactivity;
using Avalonia.Media;
using Avalonia.Threading;
using Phylum.Launcher.Windows;

namespace Phylum.Launcher.Desktop.Shell;

internal sealed partial class MainWindow : Window
{
    /// <summary>The player has closed the window, and only a game keeps the launcher running.</summary>
    private bool _endsWithGame;

    private static readonly TimeSpan ShutdownTime = TimeSpan.FromSeconds(60);

    /// <summary>The size for which the pages are made, and the most that they grow with a larger one.</summary>
    private const double PlainWidth = 1200, PlainHeight = 720, LargestZoom = 1.75;

    private bool _isComputerEnding;

    private double _zoom = 1;

    public MainWindow()
    {
        InitializeComponent();
        Fit(ClientSize);  // It had a size before it had any content
        PropertyChanged += (_, change) =>
        {
            if (change.Property == ClientSizeProperty)
            {
                Fit(change.GetNewValue<Size>());
            }
        };
    }

    /// <summary>
    /// The computer shuts down, or the player logs off. It waits until this returns, so the saving goes on inside: the
    /// frame lets everything run that needs this thread. Without it the server would be ended in the middle of a level.
    /// </summary>
    public void SaveBeforeShutdown()
    {
        if (_isComputerEnding || DataContext is not MainViewModel { HasToSave: true } main)
        {
            return;
        }
        _isComputerEnding = true;
        if (OperatingSystem.IsWindows() && TryGetPlatformHandle() is { } window)
        {
            WindowsShutdown.Explain(window.Handle, "Saving your progress");
        }
        var frame = new DispatcherFrame();
        _ = SaveAsync();
        Dispatcher.UIThread.PushFrame(frame);

        async Task SaveAsync()
        {
            await Task.WhenAny(main.SaveNowAsync(), Task.Delay(ShutdownTime));
            frame.Continue = false;
        }
    }

    /// <summary>Phylum was opened once more, maybe because this window was hidden during a game. Then it stays after it.</summary>
    public void ComeBack()
    {
        _endsWithGame = false;
        Show();
        if (WindowState == WindowState.Minimized)
        {
            WindowState = WindowState.Normal;
        }
        Activate();
    }

    /// <summary>In a window twice as large, everything is half as large again: easier to read, and there is still more room.</summary>
    private void Fit(Size window)
    {
        var larger = Math.Min(window.Width / PlainWidth, window.Height / PlainHeight);
        var zoom = Math.Round(Math.Clamp(1 + ((larger - 1) / 2), 1, LargestZoom) * 20) / 20;  // In steps, so that not every pixel lays out all again
        if (zoom != _zoom)
        {
            _zoom = zoom;
            Zoom.LayoutTransform = new ScaleTransform(zoom, zoom);
        }
    }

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
        if (_isComputerEnding || DataContext is not MainViewModel main)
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
            if (!_endsWithGame)
            {
                _endsWithGame = true;
                _ = CloseAfterAsync(main, game);
            }
        }
    }

    private static Task? RunningGame(MainViewModel main) =>
        new[] { main.Play.PlayCommand.ExecutionTask, main.Multiplayer.Join.JoinCommand.ExecutionTask }.FirstOrDefault(task => task is { IsCompleted: false });

    private async Task CloseAfterAsync(MainViewModel main, Task game)
    {
        await game.ConfigureAwait(ConfigureAwaitOptions.ContinueOnCapturedContext | ConfigureAwaitOptions.SuppressThrowing);
        if (!_endsWithGame)
        {
            return;  // It is shown again
        }
        _endsWithGame = false;
        // Only of the game that has just ended: a join may have failed long before it
        var isProblem = game == main.Play.PlayCommand.ExecutionTask ? main.Play.IsProblem : main.Multiplayer.Join.IsProblem || main.Multiplayer.Join.Loss is not null;
        if (isProblem || game.IsFaulted)
        {
            Show();  // The player has to see it
        }
        else
        {
            Close();
        }
    }
}
