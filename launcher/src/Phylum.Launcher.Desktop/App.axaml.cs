using Avalonia;
using Avalonia.Controls.ApplicationLifetimes;
using Avalonia.Markup.Xaml;
using Avalonia.Threading;
using Microsoft.Extensions.DependencyInjection;
using Microsoft.Extensions.Logging;
using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Desktop.Play;
using Phylum.Launcher.Desktop.Profiles;
using Phylum.Launcher.Desktop.Services;
using Phylum.Launcher.Desktop.Settings;
using Phylum.Launcher.Desktop.Shell;
using Phylum.Launcher.Infrastructure;

namespace Phylum.Launcher.Desktop;

/// <summary>Wires everything together. The only place that knows which class stands behind an interface.</summary>
internal sealed partial class App : Avalonia.Application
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
            desktop.MainWindow = new MainWindow { DataContext = main };
            desktop.Exit += (_, _) => services.Dispose();
        }
        base.OnFrameworkInitializationCompleted();
    }

    private static ServiceProvider Configure() => new ServiceCollection()
        .AddLogging(logging => logging.AddConsole())
        .AddSingleton(Folders.Find())
        .AddInfrastructure()
        .AddSingleton<ProfileService>()
        .AddSingleton<IFilePicker, WindowFilePicker>()
        .AddSingleton<MainViewModel>()
        .AddSingleton<PlayViewModel>()
        .AddSingleton<ProfilesViewModel>()
        .AddSingleton<SettingsViewModel>()
        .BuildServiceProvider(new ServiceProviderOptions { ValidateOnBuild = true });

    [LoggerMessage(LogLevel.Error, "Unexpected fault")]
    private static partial void LogFault(ILogger logger, Exception fault);
}
