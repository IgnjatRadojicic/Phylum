using Microsoft.Extensions.DependencyInjection;
using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Infrastructure.Profiles;

namespace Phylum.Launcher.Infrastructure;

public static class InfrastructureServices
{
    /// <summary>Expects <see cref="LauncherFolders"/> and logging to be registered by the platform.</summary>
    public static IServiceCollection AddInfrastructure(this IServiceCollection services) => services
        .AddSingleton<IProfileStore, JsonProfileStore>()
        .AddSingleton<ISaveStore, ServerSaveStore>()
        .AddSingleton<IProfileFile, ZipProfileFile>()
        .AddSingleton<INameSuggester, RandomNameSuggester>();
}
