using Microsoft.Extensions.DependencyInjection;
using Phylum.Launcher.Application.Games;
using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Application.Settings;
using Phylum.Launcher.Infrastructure.Games;
using Phylum.Launcher.Infrastructure.Profiles;
using Phylum.Launcher.Infrastructure.Settings;

namespace Phylum.Launcher.Infrastructure;

public static class InfrastructureServices
{
    /// <summary>Expects <see cref="LauncherFolders"/>, <see cref="ISteamFolders"/> and logging to be registered by the platform.</summary>
    public static IServiceCollection AddInfrastructure(this IServiceCollection services) => services
        .AddSingleton<IProfileStore, JsonProfileStore>()
        .AddSingleton<ISaveStore, ServerSaveStore>()
        .AddSingleton<IProfileFile, ZipProfileFile>()
        .AddSingleton<INameSuggester, RandomNameSuggester>()
        .AddSingleton<ISettingsStore, JsonSettingsStore>()
        .AddSingleton<IGameFolders, SteamGameFolders>();
}
