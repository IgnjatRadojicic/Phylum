using Microsoft.Extensions.DependencyInjection;
using Microsoft.Extensions.Logging;
using Phylum.Launcher.Application.Friends;
using Phylum.Launcher.Application.GameData;
using Phylum.Launcher.Application.Games;
using Phylum.Launcher.Application.Guide;
using Phylum.Launcher.Application.Logs;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Application.Servers;
using Phylum.Launcher.Application.Settings;
using Phylum.Launcher.Application.Setup;
using Phylum.Launcher.Application.Updates;
using Phylum.Launcher.Infrastructure.Friends;
using Phylum.Launcher.Infrastructure.GameData;
using Phylum.Launcher.Infrastructure.Games;
using Phylum.Launcher.Infrastructure.Guide;
using Phylum.Launcher.Infrastructure.Logs;
using Phylum.Launcher.Infrastructure.Playing;
using Phylum.Launcher.Infrastructure.Profiles;
using Phylum.Launcher.Infrastructure.Servers;
using Phylum.Launcher.Infrastructure.Settings;
using Phylum.Launcher.Infrastructure.Updates;

namespace Phylum.Launcher.Infrastructure;

public static class InfrastructureServices
{
    /// <summary>Expects <see cref="LauncherFolders"/>, <see cref="ISteamFolders"/>, <see cref="IPlatformPrograms"/>, <see cref="GameService"/>, <see cref="FriendService"/> and logging to be registered as well.</summary>
    public static IServiceCollection AddInfrastructure(this IServiceCollection services) => services
        .AddSingleton<IProfileStore, JsonProfileStore>()
        .AddSingleton<ISaveStore, ServerSaveStore>()
        .AddSingleton<ISaveBackups, Backups>()
        .AddSingleton<IProfileFile, ZipProfileFile>()
        .AddSingleton<INameSuggester, RandomNameSuggester>()
        .AddSingleton<IPlayerPictures, PlayerPictures>()
        .AddSingleton<IGameBookReader, GameBookReader>()
        .AddSingleton<ISettingsStore, JsonSettingsStore>()
        .AddSingleton<IServerCardStore, JsonServerCardStore>()
        .AddSingleton<ILogPack, ZipLogPack>()
        .AddSingleton<IUpdater, VelopackUpdater>()
        .AddSingleton<ILoggerProvider, FileLoggerProvider>()
        .AddSingleton<SteamLibraries>()
        .AddSingleton<IGameFolders, SteamGameFolders>()
        .AddSingleton<SavesLock>()
        .AddSingleton<LeftoverServers>()
        .AddSingleton<IGameServer, GameServer>()
        .AddSingleton<IFriendDoor, FriendDoor>()
        .AddSingleton<IFriendStore, JsonFriendStore>()
        .AddSingleton<IFriendVisit, FriendVisit>()
        .AddSingleton<PublicAddress>()
        .AddSingleton<IRouter, UpnpRouter>()
        .AddSingleton<IGameClient, GameClient>()
        .AddGameDataStep<GameDataUnpacker>()
        .AddGameDataStep<LevelDataWriter>();

    private static IServiceCollection AddGameDataStep<TWriter>(this IServiceCollection services) where TWriter : IGameDataWriter =>
        services.AddSingleton<ISetupStep>(provider =>
            new GameDataStep(ActivatorUtilities.CreateInstance<TWriter>(provider), provider.GetRequiredService<GameService>()));
}
