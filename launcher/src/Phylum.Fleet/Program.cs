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
using Phylum.Launcher.Infrastructure.Playing;
using Phylum.Launcher.Infrastructure.Profiles;
using Phylum.Launcher.Linux;

[assembly: SupportedOSPlatform("linux")]

// Runs one game server for the door, and nothing else: no key, no accounts, no network. If either ends, so does this program, and whoever
// runs the containers starts it again.
var place = Environment.GetEnvironmentVariable("PHYLUM_DOOR") is { Length: > 0 } door ? door : "/run/door/door.sock";
var data = Path.GetFullPath(Environment.GetEnvironmentVariable("PHYLUM_DATA") is { Length: > 0 } folder ? folder : "/var/lib/phylum");
var programs = Environment.GetEnvironmentVariable("PHYLUM_PROGRAMS") is { Length: > 0 } other ? Path.GetFullPath(other) : AppContext.BaseDirectory;
var folders = new LauncherFolders(data, Path.Combine(data, "server"), programs);

using var logs = LoggerFactory.Create(log => log.AddSimpleConsole(line => (line.SingleLine, line.TimestampFormat) = (true, "HH:mm:ss ")));
var logger = logs.CreateLogger("Phylum.Fleet");
using var stop = new CancellationTokenSource();
using var asked = PosixSignalRegistration.Create(PosixSignal.SIGTERM, Stop);
using var typed = PosixSignalRegistration.Create(PosixSignal.SIGINT, Stop);

if (Environment.GetEnvironmentVariable("PHYLUM_GAME_DATA") is { Length: > 0 } gameData)
{
    LinkData(Path.GetFullPath(gameData));
}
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
    return await new FleetShip(place, StartAsync, logger) { Crashed = ShowLastWords, Notices = Path.Combine(folders.Server, NoticeReader.FileName) }.RunAsync(stop.Token) ? 0 : 1;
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

// The programs and the game's data are read-only, and only the folder that the game server works in is not. So that one gets links
void LinkData(string from)
{
    LinkedFolder.Make(Path.Combine(folders.Server, "data"), Path.Combine(programs, "server", "data"), from);
}

// With the container goes all that lies in its memory, the game server's log as well
void ShowLastWords()
{
    const int most = 60;
    try
    {
        foreach (var name in new[] { Path.Combine(folders.Logs, "server.log"), Path.Combine(folders.Server, "crash.txt") }.Where(File.Exists))
        {
            using var file = new StreamReader(new FileStream(name, FileMode.Open, FileAccess.Read, FileShare.ReadWrite));
            var lines = new Queue<string>();
            while (file.ReadLine() is { } line)
            {
                lines.Enqueue(line.Length > 300 ? line[..300] : line);
                if (lines.Count > most)
                {
                    lines.Dequeue();
                }
            }
            Console.WriteLine($"--- the end of {Path.GetFileName(name)}\n{string.Join('\n', lines)}\n---");
        }
    }
    catch (IOException fault)
    {
        Console.Error.WriteLine($"The game server's last words cannot be read: {fault.Message}");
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
        .AddSingleton(Environment.GetEnvironmentVariable("PHYLUM_GAME_DATA") is { Length: > 0 } ? ProgramPlace.AsItCame : ProgramPlace.Copied)
        .AddInfrastructure()
        .AddLinux()
        .AddSingleton(TimeProvider.System)
        .AddSingleton<GameService>()
        .AddSingleton<LeftoverPictures>()
        .BuildServiceProvider();
    return (await services.GetRequiredService<IGameServer>().StartAsync(cancellation)).Value is { } session
        ? new FleetGame(session, services.GetRequiredService<ISaveStore>(), services.GetRequiredService<LeftoverPictures>()) : null;
}
