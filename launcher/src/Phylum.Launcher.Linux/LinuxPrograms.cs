using System.Diagnostics;
using System.Globalization;
using System.Runtime.InteropServices;
using System.Runtime.Versioning;
using System.Text.RegularExpressions;
using Phylum.Launcher.Infrastructure.Games;
using Phylum.Launcher.Infrastructure.Playing;

namespace Phylum.Launcher.Linux;

/// <summary>Runs Windows programs with the Proton that Steam installed, or else with the system's Wine.</summary>
[SupportedOSPlatform("linux")]
internal sealed partial class LinuxPrograms(SteamLibraries libraries) : IPlatformPrograms
{
    private const int Terminate = 15;

    public string ServerName => "recap_server";

    // The shell puts the output into the file and then becomes the server. Through a pipe to the launcher, the server
    // would die at its next line of output once the launcher is gone
    public ProcessStartInfo Server(string program, string log) =>
        new("/bin/sh", ["-c", "exec \"$0\" --launcher > \"$1\" 2>&1", program, log]);

    public ProcessStartInfo? WindowsProgram(string program, string file, string home)
    {
        var windowsFile = $"Z:{file.Replace('/', '\\')}";
        if (FindProton() is var (steam, proton))
        {
            Directory.CreateDirectory(home);
            // Not "run": that one starts the program through a helper that does not hand on our input
            return new ProcessStartInfo(proton, ["runinprefix", program, windowsFile])
            {
                Environment = { ["STEAM_COMPAT_DATA_PATH"] = home, ["STEAM_COMPAT_CLIENT_INSTALL_PATH"] = steam },
            };
        }
        return FindOnPath("wine") is { } wine
            ? new ProcessStartInfo(wine, [program, windowsFile]) { Environment = { ["WINEPREFIX"] = Path.Combine(home, "pfx") } }
            : null;
    }

    public void AskToEnd(Process process) => _ = Kill(process.Id, Terminate);

    /// <summary>The newest numbered Proton, because those are the finished ones. Experimental if there is no other.</summary>
    private (string Steam, string Proton)? FindProton()
    {
        var found =
            from library in libraries.List()
            let common = Path.Combine(library.Path, "steamapps", "common")
            where Directory.Exists(common)
            from folder in Directory.EnumerateDirectories(common, "Proton*")
            let proton = Path.Combine(folder, "proton")
            where File.Exists(proton)
            orderby VersionOf(Path.GetFileName(folder)) descending
            select (library.Steam, proton);
        return found.Select(place => ((string, string)?)place).FirstOrDefault();
    }

    private static double VersionOf(string folder) =>
        double.TryParse(Number().Match(folder).Value, CultureInfo.InvariantCulture, out var version) ? version : 0;

    private static string? FindOnPath(string name) => (Environment.GetEnvironmentVariable("PATH") ?? "")
        .Split(':', StringSplitOptions.RemoveEmptyEntries)
        .Select(folder => Path.Combine(folder, name))
        .FirstOrDefault(File.Exists);

    [GeneratedRegex(@"\d+(\.\d+)?")]
    private static partial Regex Number();

    [LibraryImport("libc", EntryPoint = "kill")]
    private static partial int Kill(int process, int signal);
}
