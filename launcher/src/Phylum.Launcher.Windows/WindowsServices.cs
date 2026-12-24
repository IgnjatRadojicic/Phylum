using System.Runtime.Versioning;
using Microsoft.Extensions.DependencyInjection;
using Phylum.Launcher.Infrastructure.Games;

namespace Phylum.Launcher.Windows;

[SupportedOSPlatform("windows")]
public static class WindowsServices
{
    /// <summary>What the infrastructure needs to know about Windows.</summary>
    public static IServiceCollection AddWindows(this IServiceCollection services) => services
        .AddSingleton<ISteamFolders, RegistrySteamFolders>();
}
