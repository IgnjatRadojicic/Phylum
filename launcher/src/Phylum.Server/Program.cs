using System.Runtime.Versioning;
using Microsoft.Extensions.Configuration;
using Microsoft.Extensions.DependencyInjection;
using Microsoft.Extensions.Hosting;
using Phylum.Launcher.Application.Friends;
using Phylum.Launcher.Application.Games;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Application.Setup;
using Phylum.Launcher.Infrastructure;
using Phylum.Launcher.Linux;
using Phylum.Server;

[assembly: SupportedOSPlatform("linux")]

const string Help = """
    phylum-server run             hosts until it is stopped (systemd does this)
    phylum-server invite          makes a code for one player, good for 24 hours
    phylum-server who             who is here
    phylum-server remove NAME     sends a player away
    phylum-server setup FOLDER    reads what the server needs out of the game in that folder, once

    The data folder is PHYLUM_DATA, or /var/lib/phylum if it is there, or ~/.local/share/PhylumServer. Settings: appsettings.json in it.
    """;

var folders = DataFolder.Find();
using var stop = new CancellationTokenSource();
switch (args)
{
    case ["run"]:
        return await RunAsync();
    case ["setup", var game]:
        return await SetUpAsync(game);
    case ["invite" or "who"] or ["remove", ..]:
        if (await Desk.AskAsync(folders, string.Join(' ', args), stop.Token) is { } answer)
        {
            Console.WriteLine(answer);
            return 0;
        }
        Console.Error.WriteLine($"No server is running with the data in {folders.Data}, or it runs as another user.");
        return 1;
    default:
        Console.WriteLine(Help);
        return args is ["help" or "--help"] ? 0 : 1;
}

async Task<int> RunAsync()
{
    var builder = Host.CreateApplicationBuilder(new HostApplicationBuilderSettings { ContentRootPath = AppContext.BaseDirectory });
    ServerOptions options;
    List<string> problems;
    try
    {
        var file = Path.Combine(folders.Data, "appsettings.json");
        builder.Configuration.AddJsonFile(file, optional: true);  // How much is logged
        // From the file alone: the builder also has every environment variable, and one called NAME or PORT would count
        options = new ConfigurationBuilder().AddJsonFile(file, optional: true).Build().Get<ServerOptions>() ?? new ServerOptions();
        problems = [.. options.Problems()];
    }
    catch (Exception fault) when (fault is InvalidDataException or InvalidOperationException)
    {
        (options, problems) = (new ServerOptions(), [fault.GetBaseException().Message]);
    }
    if (problems.Count > 0)
    {
        Console.Error.WriteLine($"The settings in {folders.Data}/appsettings.json are not right:\n  {string.Join("\n  ", problems)}");
        return 1;
    }
    if (!Directory.Exists(folders.ServerData))
    {
        Console.Error.WriteLine($"The game's data is missing in {folders.ServerData}. Run: phylum-server setup FOLDER_OF_THE_GAME");
        return 1;
    }
    AddServices(builder.Services)
        .AddSingleton(options)
        .AddSingleton(new ServerSize(options.Guests))
        .AddSingleton(new DoorPort(options.Port, IsFixed: true))
        .AddOwnAddress(options.Address)
        .AddSingleton<ServerIdentity>()
        .AddSingleton<OpenedDoor>()
        .AddSingleton<Restarts>()
        .AddSingleton<Pulse>()
        .AddSingleton<CrashLogs>()
        .AddSystemd()
        .Configure<HostOptions>(host => host.ShutdownTimeout = TimeSpan.FromSeconds(110))  // Everybody gets their progress, then the game server saves
        .AddHostedService<GameHost>()
        .AddHostedService<Desk>()
        .AddHostedService<BackupKeeper>()
        .AddHostedService<LogLimit>();
    await builder.Build().RunAsync();
    return Environment.ExitCode;
}

async Task<int> SetUpAsync(string game)
{
    Console.WriteLine($"The server's data goes to {folders.Data}");
    await using var services = AddServices(new ServiceCollection().AddLogging()).AddSingleton<SetupService>().BuildServiceProvider();
    if (!(await services.GetRequiredService<GameService>().ChooseAsync(Path.GetFullPath(game))).IsSuccess)
    {
        Console.Error.WriteLine($"There is no Darkspore in {game}.");
        return 1;
    }
    var error = await services.GetRequiredService<SetupService>().RunAsync(new Shown());
    Console.WriteLine(error is null ? "Ready. The game's folder is no longer needed." : $"It did not work: {error}");
    return error is null ? 0 : 1;
}

IServiceCollection AddServices(IServiceCollection services) => services
    .AddSingleton(folders)
    .AddInfrastructure()
    .AddLinux()
    .AddSingleton(TimeProvider.System)
    .AddSingleton<GameService>();

internal sealed class Shown : IProgress<SetupProgress>
{
    private (SetupStage, int) _last;

    public void Report(SetupProgress value)
    {
        var now = (value.Stage, (int)(value.Fraction * 10) * 10);
        if (now != _last)
        {
            _last = now;
            Console.WriteLine($"{value.Stage}: {now.Item2} %");
        }
    }
}
