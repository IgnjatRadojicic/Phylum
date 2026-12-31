using Microsoft.Extensions.DependencyInjection;
using Microsoft.Extensions.DependencyInjection.Extensions;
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
using Phylum.Launcher.Infrastructure.GameData.NewItems;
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
    public static IServiceCollection AddInfrastructure(this IServiceCollection services)
    {
        services.TryAddSingleton(ServerSize.Home);  // These unless somebody has registered others
        services.TryAddSingleton(ServerRules.Home);
        services.TryAddSingleton(DoorPort.Home);
        services.TryAddSingleton(ProgramPlace.Copied);
        return services
        .AddSingleton<IProfileStore, JsonProfileStore>()
        .AddSingleton<ISaveStore, ServerSaveStore>()
        .AddSingleton<ISaveBackups, Backups>()
        .AddSingleton<IProfileFile, ZipProfileFile>()
        .AddSingleton<IDarkspinSaves, DarkspinSaves>()
        .AddSingleton<INameSuggester, RandomNameSuggester>()
        .AddSingleton<IPlayerPictures, PlayerPictures>()
        .AddSingleton<IGameDataPack, TarGameDataPack>()
        .AddSingleton<IHostCatalogue, HostCatalogue>()
        .AddSingleton<IGameBookReader, GameBookReader>()
        .AddSingleton<ISettingsStore, JsonSettingsStore>()
        .AddSingleton<IServerCardStore, JsonServerCardStore>()
        .AddSingleton<ISavedServerStore, JsonSavedServerStore>()
        .AddSingleton<ILogPack, ZipLogPack>()
        .AddSingleton<IUpdater, VelopackUpdater>()
        .AddSingleton<ILoggerProvider, FileLoggerProvider>()
        .AddSingleton<SteamLibraries>()
        .AddSingleton<IGameFolders, SteamGameFolders>()
        .AddSingleton<SavesLock>()
        .AddSingleton<LeftoverServers>()
        .AddSingleton<IGameServer, GameServer>()
        .AddSingleton<IFriendDoor, FriendDoor>()
        .AddSingleton<IPastVisitors, PastVisitors>()
        .AddSingleton<IFriendStore, JsonFriendStore>()
        .AddSingleton<IFriendVisit, FriendVisit>()
        .AddSingleton<PublicAddress>()
        .AddSingleton<IRouter, UpnpRouter>()
        .AddSingleton<IGameClient, GameClient>()
        .AddSingleton<INewItemsFile, NewItemsFile>()
        .AddGameDataStep<GameDataUnpacker>()
        .AddGameDataStep<LevelDataWriter>();
    }

    /// <summary>In place of a home's router, for a computer that stands on the internet itself. After <see cref="AddInfrastructure"/>.</summary>
    /// <param name="address">Its address or domain, or null to ask what the internet sees.</param>
    public static IServiceCollection AddOwnAddress(this IServiceCollection services, string? address) =>
        services.AddSingleton<IRouter>(provider => new OwnAddress(address, provider.GetRequiredService<PublicAddress>()));

    private static IServiceCollection AddGameDataStep<TWriter>(this IServiceCollection services) where TWriter : IGameDataWriter =>
        services.AddSingleton<ISetupStep>(provider =>
            new GameDataStep(ActivatorUtilities.CreateInstance<TWriter>(provider), provider.GetRequiredService<GameService>()));
}
