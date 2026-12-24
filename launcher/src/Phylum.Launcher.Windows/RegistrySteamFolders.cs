using System.Runtime.Versioning;
using Microsoft.Win32;
using Phylum.Launcher.Infrastructure.Games;

namespace Phylum.Launcher.Windows;

/// <summary>Steam writes its folder into the registry, once for the user and once for the computer.</summary>
[SupportedOSPlatform("windows")]
internal sealed class RegistrySteamFolders : ISteamFolders
{
    public IEnumerable<string> List()
    {
        (string Key, string Value)[] places =
        [
            (@"HKEY_CURRENT_USER\Software\Valve\Steam", "SteamPath"),
            (@"HKEY_LOCAL_MACHINE\SOFTWARE\WOW6432Node\Valve\Steam", "InstallPath"),
        ];
        foreach (var (key, value) in places)
        {
            if (Registry.GetValue(key, value, null) is string { Length: > 0 } folder)
            {
                yield return Path.GetFullPath(folder);  // The first one has forward slashes
            }
        }
    }
}
