using System.Runtime.Versioning;
using Microsoft.Extensions.DependencyInjection;
using Phylum.Launcher.Infrastructure.Games;
using Phylum.Launcher.Infrastructure.Playing;

namespace Phylum.Launcher.Linux;

[SupportedOSPlatform("linux")]
public static class LinuxServices
{
    /// <summary>What the infrastructure needs to know about Linux.</summary>
    public static IServiceCollection AddLinux(this IServiceCollection services) => services
        .AddSingleton<ISteamFolders, HomeSteamFolders>()
        .AddSingleton<IPlatformPrograms, LinuxPrograms>();
}
