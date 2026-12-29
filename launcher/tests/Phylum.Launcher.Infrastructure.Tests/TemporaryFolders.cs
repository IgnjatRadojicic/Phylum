using Microsoft.Extensions.DependencyInjection;
using Phylum.Launcher.Application.Friends;
using Phylum.Launcher.Application.Games;
using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Infrastructure.Games;
using Phylum.Launcher.Infrastructure.Playing;
using Phylum.Launcher.Infrastructure.Tests.Playing;

namespace Phylum.Launcher.Infrastructure.Tests;

/// <summary>A computer's folders, empty at first and gone after the test, with the real classes working on them.</summary>
internal sealed class TemporaryFolders : IDisposable
{
    private readonly string _root = Directory.CreateTempSubdirectory("phylum-test-").FullName;
    private readonly ServiceProvider _services;

    public TemporaryFolders()
    {
        Folders = new LauncherFolders(Path.Combine(_root, "launcher"), Path.Combine(_root, "server"), Path.Combine(_root, "programs"));
        _services = new ServiceCollection().AddLogging().AddSingleton(Folders).AddSingleton<ISteamFolders>(new OneSteam(Steam)).AddInfrastructure()
            .AddSingleton<IPlatformPrograms>(Programs).AddSingleton(TimeProvider.System).AddSingleton<IRouter, NoRouter>()  // Never this home's real one
            .AddSingleton<ProfileService>().AddSingleton<FriendService>().AddSingleton<GameService>()
            .BuildServiceProvider(new ServiceProviderOptions { ValidateOnBuild = true });
    }

    public LauncherFolders Folders { get; }

    public ScriptPrograms Programs { get; } = new();

    public string Steam => Path.Combine(_root, "Steam");

    public string ProfilesPath => Path.Combine(Folders.Data, "profiles.json");

    public T Get<T>() where T : notnull => _services.GetRequiredService<T>();

    public string SavePath(string account) => Path.Combine(Folders.Saves, account + ".xml");

    public void AddServerSave(string account, string player, string password = "hunter2")
    {
        Directory.CreateDirectory(Folders.Saves);
        File.WriteAllText(SavePath(account), $"""
            <?xml version="1.0" encoding="ISO-8859-1"?>
            <user>
            	<name>{player}</name>
            	<password>{password}</password>
            	<account>
            		<tutorial_completed>Y</tutorial_completed>
            		<chain_progression>7</chain_progression>
            	</account>
            </user>
            """);
    }

    /// <summary>Puts a game with empty files into a Steam library.</summary>
    public static string AddGame(string library, string version = "5.3.0.103")
    {
        var game = Path.Combine(library, "steamapps", "common", "Darkspore");
        Directory.CreateDirectory(Path.Combine(game, "DarksporeBin"));
        Directory.CreateDirectory(Path.Combine(game, "Data"));
        foreach (var package in (string[])["AssetData_Binary", "Levels", "PreBaked", "ServerData"])
        {
            File.WriteAllText(Path.Combine(game, "Data", package + ".package"), "");
        }
        File.WriteAllText(Path.Combine(game, "DarksporeBin", "Darkspore.exe"), "");
        File.WriteAllText(Path.Combine(game, "DarksporeBin", "version_bin.txt"), version + "\r\n");
        return game;
    }

    public void Dispose()
    {
        _services.Dispose();
        Directory.Delete(_root, recursive: true);
    }
}

internal sealed class NoRouter : IRouter
{
    public Task<RouterDoor> OpenAsync(int port, CancellationToken cancellation) => Task.FromResult(new RouterDoor(RouterAnswer.ByHand, null, null));
}

internal sealed class OneSteam(string folder) : ISteamFolders
{
    public IEnumerable<string> List() => [folder];
}
