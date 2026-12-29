using Avalonia;
using Phylum.Launcher.Desktop.Services;
using Phylum.Launcher.Infrastructure.Updates;
using Velopack;

namespace Phylum.Launcher.Desktop;

internal static class Program
{
    [STAThread]
    public static int Main(string[] args)
    {
        // Has to be first: the installer calls the launcher at some steps, and this answers it. By itself it would also
        // install a waiting update right here, and end a Phylum that still has a game
        VelopackApp.Build().SetAutoApplyOnStartup(false).Run();

        var folder = Folders.Find().Data;
        using var only = OnlyOne.TryTake(folder);
        if (args is [ServerFiles.Option, var file])
        {
            return only is null ? ServerFiles.IsOpen : ServerFiles.Write(file);
        }
        if (only is null)
        {
            OnlyOne.AskFirst(folder);
            return 0;
        }
        return WaitingUpdate.Install(args) ? 0 : BuildAvaloniaApp(only).StartWithClassicDesktopLifetime(args);
    }

    private static AppBuilder BuildAvaloniaApp(OnlyOne only) => AppBuilder.Configure(() => new App(only)).UsePlatformDetect().LogToTrace();
}
