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

    /// <summary>
    /// Steam's runtime closes the input, and we need it to sign in. So it travels as number 5, which the runtime is told to
    /// hand on, and becomes the input again inside.
    /// </summary>
    private const string InRuntime = """exec "$0" --pass-fd=5 -- /bin/sh -c 'exec "$0" "$@" <&5 5<&-' "$@" 5<&0""";

    public string ServerName => "recap_server";

    // The shell puts the output into the file and then becomes the server. Through a pipe to the launcher, the server
    // would die at its next line of output once the launcher is gone. It adds to the file, so somebody may empty that meanwhile
    public ProcessStartInfo Server(string program, string log) =>
        new("/bin/sh", ["-c", ": > \"$1\"; exec \"$0\" --launcher >> \"$1\" 2>&1", program, log]);

    public ProcessStartInfo? WindowsProgram(string program, string file, string home, string folder)
    {
        var windowsFile = WindowsPath(file);
        Directory.CreateDirectory(home);  // Wine makes only the last folder of its path itself
        if (FindProton() is var (steam, proton))
        {
            // Not "run": that one starts the program through a helper that does not hand on our input
            string[] command = [proton, "runinprefix", program, windowsFile];
            var start = FindRuntime(proton) is { } runtime
                ? new ProcessStartInfo("/bin/sh", ["-c", InRuntime, runtime, .. command])
                : new ProcessStartInfo(command[0], command[1..]);
            start.Environment["STEAM_COMPAT_DATA_PATH"] = home;
            start.Environment["STEAM_COMPAT_CLIENT_INSTALL_PATH"] = steam;
            // The runtime shows a program the player's own folder, but no other disks unless told
            start.Environment["STEAM_COMPAT_MOUNTS"] = string.Join(':', home, folder, Path.GetDirectoryName(proton), Path.GetDirectoryName(program), Path.GetDirectoryName(Path.GetDirectoryName(file)));
            return start;
        }
        return FindOnPath("wine") is { } wine
            ? new ProcessStartInfo(wine, [program, windowsFile]) { Environment = { ["WINEPREFIX"] = Path.Combine(home, "pfx") } }
            : null;
    }

    public string WindowsPath(string folder) => $"Z:{folder.Replace('/', '\\')}";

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

    /// <summary>
    /// The set of Linux libraries that Steam runs this Proton in, 32-bit ones among them. Many systems do not have those, and
    /// without them the game ends at once. Null if it is not there: then the system's own have to do.
    /// </summary>
    private string? FindRuntime(string proton)
    {
        var manifest = Path.Combine(Path.GetDirectoryName(proton)!, "toolmanifest.vdf");
        if (!File.Exists(manifest) || NeededTool().Match(File.ReadAllText(manifest)) is not { Success: true } needed)
        {
            return null;
        }
        var found =
            from library in libraries.List()
            let apps = Path.Combine(library.Path, "steamapps")
            let entry = Path.Combine(apps, $"appmanifest_{needed.Groups[1].Value}.acf")
            where File.Exists(entry)
            let folder = InstallFolder().Match(File.ReadAllText(entry))
            where folder.Success
            let run = Path.Combine(apps, "common", folder.Groups[1].Value, "run")
            where File.Exists(run)
            select run;
        return found.FirstOrDefault();
    }

    private static double VersionOf(string folder) =>
        double.TryParse(Number().Match(folder).Value, CultureInfo.InvariantCulture, out var version) ? version : 0;

    private static string? FindOnPath(string name) => (Environment.GetEnvironmentVariable("PATH") ?? "")
        .Split(':', StringSplitOptions.RemoveEmptyEntries)
        .Select(folder => Path.Combine(folder, name))
        .FirstOrDefault(File.Exists);

    [GeneratedRegex("""
        "require_tool_appid"\s+"(\d+)"
        """)]
    private static partial Regex NeededTool();

    [GeneratedRegex("""
        "installdir"\s+"([^"/]+)"
        """)]
    private static partial Regex InstallFolder();

    [GeneratedRegex(@"\d+(\.\d+)?")]
    private static partial Regex Number();

    [LibraryImport("libc", EntryPoint = "kill")]
    private static partial int Kill(int process, int signal);
}
