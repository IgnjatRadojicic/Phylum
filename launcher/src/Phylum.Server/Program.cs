using System.Data.Common;
using System.Runtime.Versioning;
using Microsoft.Extensions.Configuration;
using Microsoft.Extensions.DependencyInjection;
using Microsoft.Extensions.Hosting;
using Microsoft.Extensions.Logging;
using Phylum.Fleets;
using Phylum.Launcher.Application.Friends;
using Phylum.Launcher.Application.GameData;
using Phylum.Launcher.Application.Games;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Application.Setup;
using Phylum.Launcher.Infrastructure;
using Phylum.Launcher.Infrastructure.Profiles;
using Phylum.Launcher.Linux;
using Phylum.Server;
using Phylum.Server.Accounts;

[assembly: SupportedOSPlatform("linux")]

const string Help = """
    phylum-server run             hosts until it is stopped (the container does this)
    phylum-server address         what players put in to join. It is no secret and does not end
    phylum-server address full    the same with the server's key in it, for whoever wants to be sure at the first visit
    phylum-server invite          a code for one player, good for 24 hours. It puts them on the whitelist
    phylum-server who             who is here
    phylum-server fleets          who is in which fleet
    phylum-server players         everybody who has an account
    phylum-server waiting         who wants to join and is not on the whitelist
    phylum-server allow NAME      puts somebody on the whitelist. @3 is number 3 of those who wait
    phylum-server remove NAME     sends somebody home, and takes them off the whitelist
    phylum-server kick NAME, MINUTES REASON    sends somebody home, who can come back after 0, 10 or 60 minutes
    phylum-server note NAME, TEXT    only admins and moderators read it, on the player's page
    phylum-server ban NAME, DAYS REASON    "forever" works in place of the days
    phylum-server unban NAME
    phylum-server mute NAME, MINUTES REASON    they write nothing in the chat for so long
    phylum-server unmute NAME
    phylum-server unlock NAME, HERO    such as Blitz Alpha. The same with "lock"
    phylum-server grant NAME, WHAT    "pick" for a hero of their choice, or "item NUMBER LEVEL RARITY"
    phylum-server take NAME, item NUMBER    one of their own items
    phylum-server withdraw NAME, NUMBER    what still waits does not happen after all
    phylum-server say TEXT        everybody reads it in the chat
    phylum-server newcode NAME    gives somebody a new recovery code at their next visit
    phylum-server earlier NAME    what somebody had before their last visits
    phylum-server restore NAME, NUMBER    gives them back one of those
    phylum-server restore-backup FILE    goes back to a backup. Only while the server is stopped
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
    case ["restore-backup", var file]:
        return await RestoreAsync(file);
    case [var order, ..] when DeskTalk.Orders.Contains(order):
        if (await Desk.AskAsync(folders, args, stop.Token) is { } answer)
        {
            var isDone = answer is not (Desk.Failed or Desk.TooLong);
            await (isDone ? Console.Out : Console.Error).WriteLineAsync(answer);
            return isDone ? 0 : 1;
        }
        Console.Error.WriteLine($"No server is running with the data in {folders.Data}, or it runs as another user.");
        return 1;
    default:
        Console.WriteLine(Help);
        return args is ["help" or "--help"] ? 0 : 1;
}

async Task<int> RunAsync()
{
    // Where the fleets come in. The game servers never run here, beside the accounts and the keys
    if (Environment.GetEnvironmentVariable("PHYLUM_FLEETS") is not { Length: > 0 } fleets)
    {
        Console.Error.WriteLine("The server runs in containers, the game servers apart from the accounts. docs/hosting.md tells how.");
        return 1;
    }
    var harbour = Path.GetFullPath(fleets);
    var builder = Host.CreateApplicationBuilder(new HostApplicationBuilderSettings { ContentRootPath = AppContext.BaseDirectory });
    builder.Logging.ClearProviders().AddSimpleConsole(line => (line.SingleLine, line.TimestampFormat) = (true, "HH:mm:ss "));
    ServerOptions options;
    List<string> problems;
    try
    {
        var file = SettingsKeeper.PlaceIn(folders);
        builder.Configuration.AddJsonFile(file, optional: true);  // How much is logged
        options = SettingsKeeper.Load(File.Exists(file) ? await File.ReadAllTextAsync(file) : null);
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
    // Before anything is touched. The fleets' folder as well: it may be the same for servers with different data
    using var alone = OnlyOne.TryBegin(folders.Data);
    using var aloneWithFleets = OnlyOne.TryBegin(Path.GetDirectoryName(FleetHarbour.PlaceOf(harbour, 0))!);
    if (alone is null || aloneWithFleets is null)
    {
        Console.Error.WriteLine($"A server is running already with {(alone is null ? $"the data in {folders.Data}" : $"the fleets at {harbour}")}. This one ends, and nothing has changed.");
        return 1;
    }
    AddServices(builder.Services)
        .AddSingleton(options)
        .AddSingleton(new ServerSize(options.Guests))
        .AddSingleton(options.AllRules)
        .AddSingleton(new DoorPort(options.Port, IsFixed: true))
        .AddOwnAddress(options.Address)
        .AddSingleton<ServerIdentity>()
        .AddSingleton<AccountStore>()
        .AddSingleton<AccountAdmin>()
        .AddSingleton<PlayerBook>()
        .AddSingleton<NewcomerLimit>()
        .AddSingleton<IEntry, AccountEntry>()
        .AddSingleton<SettingsKeeper>()
        .AddSingleton<PlayersData>()
        .AddSingleton<ChangeBook>()
        .AddSingleton<IWaitingChanges>(services => services.GetRequiredService<ChangeBook>())
        .AddSingleton(new Catalogue(Environment.GetEnvironmentVariable("PHYLUM_PICTURES")))
        .AddSingleton<Giving>()
        .AddSingleton<Orders>()
        .AddSingleton<OpenedDoor>()
        .AddSingleton<Pulse>()
        .AddSingleton<LeftoverPictures>()
        .AddSingleton(new PictureRoom(options.PicturesMegabytes * 1024L * 1024L))
        .AddSingleton<SaveVault>()
        .Configure<HostOptions>(host => host.ShutdownTimeout = TimeSpan.FromSeconds(110))  // Everybody gets their progress, then the game server saves
        .AddHostedService<NumbersKeeper>()  // Before the door, as the last one started is the first one stopped
        .AddHostedService<GameHost>()
        .AddHostedService<VisitKeeper>()
        .AddHostedService<ChangeKeeper>()
        .AddHostedService<Desk>()
        .AddSingleton<BackupKeeper>()
        .AddHostedService(services => services.GetRequiredService<BackupKeeper>())
        .AddSingleton<BackupWish>()
        .AddHostedService<PictureKeeper>()
        .AddSingleton(new FleetNames([.. options.FleetNames]))
        .AddSingleton(services => ActivatorUtilities.CreateInstance<FleetHarbour>(services, harbour))
        .AddSingleton<IGameServer>(services => services.GetRequiredService<FleetHarbour>());
    if (Environment.GetEnvironmentVariable("PHYLUM_DESK") is { Length: > 0 } desk)
    {
        // Not AddHostedService: that one takes only one of each kind
        builder.Services.AddSingleton<IHostedService>(services => ActivatorUtilities.CreateInstance<Desk>(services, Path.GetFullPath(desk)));
    }
    using var host = builder.Build();
    try
    {
        if (await host.Services.GetRequiredService<BackupWish>().FulfilAsync(async (spare, token) => await host.Services.GetRequiredService<BackupKeeper>().KeepAsync(token, spare), stop.Token) is { } outcome)
        {
            Console.WriteLine(outcome);
        }
    }
    catch (Exception fault) when (fault is IOException or UnauthorizedAccessException or InvalidDataException)
    {
        Console.Error.WriteLine($"The server does not start, so that nothing is lost. {fault.Message}");
        return 1;
    }
    try
    {
        await host.Services.GetRequiredService<AccountStore>().PrepareAsync(stop.Token);
    }
    catch (DbException fault)
    {
        Console.Error.WriteLine($"The database with the accounts does not work: {fault.Message}");
        return 1;
    }
    host.Services.GetRequiredService<FleetHarbour>().Open();
    await host.RunAsync();
    return Environment.ExitCode;
}

async Task<int> RestoreAsync(string file)
{
    using var alone = OnlyOne.TryBegin(folders.Data);
    if (alone is null)
    {
        Console.Error.WriteLine("The server is running. Stop it first.");
        return 1;
    }
    try
    {
        if (BackupReader.UndoHalf(folders))  // Nothing of it is used before that
        {
            Console.WriteLine("The last time was cut off in the middle. Everything was put back as it was before that.");
        }
        var before = await BackupReader.RestoreAsync(folders, file, TimeProvider.System, stop.Token);
        Console.WriteLine($"Done. What was there until now is in {before}.");
        return 0;
    }
    catch (Exception fault) when (fault is IOException or UnauthorizedAccessException or InvalidDataException)
    {
        Console.Error.WriteLine(BackupReader.IsUnfinished(folders) ? $"It was cut off in the middle, so do not start the server. {fault.Message}" : $"Nothing has changed: {fault.Message}");
        return 1;
    }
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
    if (error is null)
    {
        try
        {
            await services.GetRequiredService<IHostCatalogue>().WriteAsync();
        }
        catch (Exception fault) when (fault is IOException or UnauthorizedAccessException or InvalidDataException)
        {
            Console.Error.WriteLine($"The pictures for the panel are missing: {fault.Message}");  // The server works without them
        }
    }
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
