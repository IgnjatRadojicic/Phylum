using Microsoft.Extensions.DependencyInjection;
using Phylum.Launcher.Application.Profiles;

namespace Phylum.Launcher.Infrastructure.Tests.Profiles;

/// <summary>A computer's folders, empty at first and gone after the test, with the real classes working on them.</summary>
internal sealed class TemporaryFolders : IDisposable
{
    private readonly string _root = Directory.CreateTempSubdirectory("phylum-test-").FullName;
    private readonly ServiceProvider _services;

    public TemporaryFolders()
    {
        Folders = new LauncherFolders(Path.Combine(_root, "launcher"), Path.Combine(_root, "server", "user"));
        _services = new ServiceCollection().AddLogging().AddSingleton(Folders).AddInfrastructure().AddSingleton<ProfileService>()
            .BuildServiceProvider(new ServiceProviderOptions { ValidateOnBuild = true });
    }

    public LauncherFolders Folders { get; }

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

    public void Dispose()
    {
        _services.Dispose();
        Directory.Delete(_root, recursive: true);
    }
}
