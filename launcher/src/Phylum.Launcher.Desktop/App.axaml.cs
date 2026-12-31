using Avalonia;
using Avalonia.Controls.ApplicationLifetimes;
using Avalonia.Markup.Xaml;
using Avalonia.Threading;
using Microsoft.Extensions.DependencyInjection;
using Microsoft.Extensions.Logging;
using Phylum.Launcher.Application.Friends;
using Phylum.Launcher.Application.GameData;
using Phylum.Launcher.Application.Games;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Application.Servers;
using Phylum.Launcher.Application.Setup;
using Phylum.Launcher.Desktop.Friends;
using Phylum.Launcher.Desktop.Guide;
using Phylum.Launcher.Desktop.Multiplayer;
using Phylum.Launcher.Desktop.Play;
using Phylum.Launcher.Desktop.Profiles;
using Phylum.Launcher.Desktop.Services;
using Phylum.Launcher.Desktop.Settings;
using Phylum.Launcher.Desktop.Setup;
using Phylum.Launcher.Desktop.Shell;
using Phylum.Launcher.Desktop.Updates;
using Phylum.Launcher.Infrastructure;
using Phylum.Launcher.Linux;
using Phylum.Launcher.Windows;

namespace Phylum.Launcher.Desktop;

/// <summary>Wires everything together. The only place that knows which class stands behind an interface.</summary>
internal sealed partial class App(OnlyOne only) : Avalonia.Application
{
    public override void Initialize() => AvaloniaXamlLoader.Load(this);

    public override void OnFrameworkInitializationCompleted()
    {
        if (ApplicationLifetime is IClassicDesktopStyleApplicationLifetime desktop)
        {
            var services = Configure();
            var main = services.GetRequiredService<MainViewModel>();
            var logger = services.GetRequiredService<ILogger<App>>();
            Dispatcher.UIThread.UnhandledException += (_, fault) =>
            {
                LogFault(logger, fault.Exception);
                main.Fault = $"Something went wrong: {fault.Exception.Message}";
                fault.Handled = true;
            };
            var window = new MainWindow { DataContext = main };
            desktop.MainWindow = window;
            only.Asked += () => Dispatcher.UIThread.Post(window.ComeBack);
            desktop.ShutdownRequested += (_, _) => window.SaveBeforeShutdown();
            desktop.Exit += (_, _) => services.Dispose();
        }
        base.OnFrameworkInitializationCompleted();
    }

    internal static ServiceProvider Configure() => AddPlatform(new ServiceCollection())
        .AddLogging(logging => logging.AddConsole())
        .AddSingleton(Folders.Find())
        .AddInfrastructure()
        .AddSingleton<ProfileService>()
        .AddSingleton<RestoreService>()
        .AddSingleton<GameService>()
        .AddSingleton<ServerRunner>()
        .AddSingleton<PlayService>()
        .AddSingleton<HostService>()
        .AddSingleton<JoinService>()
        .AddSingleton<SavedServerService>()
        .AddSingleton<FriendService>()
        .AddSingleton(TimeProvider.System)
        .AddSingleton<ISetupStep, FindGameStep>()
        .AddSingleton<NewItemsService>()
        .AddSingleton<ISetupStep>(provider => provider.GetRequiredService<NewItemsService>())
        .AddSingleton<SetupService>()
        .AddSingleton<HostFilesService>()
        .AddSingleton<IFilePicker, WindowFilePicker>()
        .AddSingleton<ILinkOpener, WindowLinkOpener>()
        .AddSingleton<IIconMaker, IconMaker>()
        .AddSingleton<IClipboardWriter, WindowClipboardWriter>()
        .AddSingleton<InUse>()
        .AddSingleton<MainViewModel>()
        .AddSingleton<PlayViewModel>()
        .AddSingleton<FriendsViewModel>()
        .AddSingleton<MultiplayerViewModel>()
        .AddSingleton<HostViewModel>()
        .AddSingleton<DoorViewModel>()
        .AddSingleton<JoinViewModel>()
        .AddSingleton<ServersViewModel>()
        .AddSingleton<ProfilesViewModel>()
        .AddSingleton<GuideViewModel>()
        .AddSingleton<SettingsViewModel>()
        .AddSingleton<SetupViewModel>()
        .AddSingleton<UpdatesViewModel>()
        .BuildServiceProvider(new ServiceProviderOptions { ValidateOnBuild = true });

    private static IServiceCollection AddPlatform(IServiceCollection services)
    {
        if (OperatingSystem.IsWindows())
        {
            WindowsShutdown.ComeFirst();
            return services.AddWindows();
        }
        if (OperatingSystem.IsLinux())
        {
            return services.AddLinux();
        }
        throw new PlatformNotSupportedException("The launcher runs on Windows and Linux.");
    }

    [LoggerMessage(LogLevel.Error, "Unexpected fault")]
    private static partial void LogFault(ILogger logger, Exception fault);
}
