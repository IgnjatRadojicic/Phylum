using System.Runtime.InteropServices;
using System.Runtime.Versioning;
using Microsoft.Extensions.DependencyInjection;
using Microsoft.Extensions.Logging;
using Phylum.Fleets;
using Phylum.Launcher.Application.Games;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Infrastructure;
using Phylum.Launcher.Infrastructure.Logs;
using Phylum.Launcher.Infrastructure.Profiles;
using Phylum.Launcher.Linux;

[assembly: SupportedOSPlatform("linux")]

// Runs one game server for the door, and nothing else: no key, no accounts, no network. If either ends, so does this program, and whoever
// runs the containers starts it again.
var place = Environment.GetEnvironmentVariable("PHYLUM_DOOR") is { Length: > 0 } door ? door : "/run/phylum/door.sock";
var data = Path.GetFullPath(Environment.GetEnvironmentVariable("PHYLUM_DATA") is { Length: > 0 } folder ? folder : "/var/lib/phylum");
var programs = Environment.GetEnvironmentVariable("PHYLUM_PROGRAMS") is { Length: > 0 } other ? Path.GetFullPath(other) : AppContext.BaseDirectory;
var folders = new LauncherFolders(data, Path.Combine(data, "server"), programs);

using var logs = LoggerFactory.Create(log => log.AddSimpleConsole(line => (line.SingleLine, line.TimestampFormat) = (true, "HH:mm:ss ")));
var logger = logs.CreateLogger("Phylum.Fleet");
using var stop = new CancellationTokenSource();
using var asked = PosixSignalRegistration.Create(PosixSignal.SIGTERM, Stop);
using var typed = PosixSignalRegistration.Create(PosixSignal.SIGINT, Stop);

if (!Directory.Exists(folders.ServerData))
{
    Console.Error.WriteLine($"The game's data is missing in {folders.ServerData}.");
    return 1;
}
ServiceProvider? services = null;
using var cutting = new Timer(_ =>
{
    try
    {
        LogCutter.Cut(folders);
    }
    catch (Exception fault) when (fault is IOException or UnauthorizedAccessException)
    {
        Console.Error.WriteLine($"The game server's log has grown large and could not be cut: {fault.Message}");
    }
}, null, LogCutter.Every, LogCutter.Every);
try
{
    return await new FleetShip(place, StartAsync, logger).RunAsync(stop.Token) ? 0 : 1;
}
catch (OperationCanceledException) when (stop.IsCancellationRequested)
{
    return 0;  // Before the game server was there
}
catch (IOException fault)
{
    Console.Error.WriteLine($"The door does not talk to us: {fault.Message}");
    return 1;
}
finally
{
    if (services is not null)
    {
        await services.DisposeAsync();
    }
}

void Stop(PosixSignalContext signal)
{
    signal.Cancel = true;  // Everybody's progress is saved first
    stop.Cancel();
}

async Task<FleetGame?> StartAsync(ServerSize size, ServerRules rules, CancellationToken cancellation)
{
    services = new ServiceCollection()
        .AddLogging(log => log.AddSimpleConsole(line => (line.SingleLine, line.TimestampFormat) = (true, "HH:mm:ss ")))
        .AddSingleton(folders)
        .AddSingleton(size)
        .AddSingleton(rules)
        .AddInfrastructure()
        .AddLinux()
        .AddSingleton(TimeProvider.System)
        .AddSingleton<GameService>()
        .AddSingleton<LeftoverPictures>()
        .BuildServiceProvider();
    return (await services.GetRequiredService<IGameServer>().StartAsync(cancellation)).Value is { } session
        ? new FleetGame(session, services.GetRequiredService<ISaveStore>(), services.GetRequiredService<LeftoverPictures>()) : null;
}
