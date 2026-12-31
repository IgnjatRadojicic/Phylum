using System.Diagnostics;
using System.Runtime.Versioning;
using Phylum.Launcher.Infrastructure.Games;
using Phylum.Launcher.Linux;

namespace Phylum.Launcher.Infrastructure.Tests.Playing;

/// <summary>With scripts in the place of Proton and of Steam's runtime.</summary>
[SupportedOSPlatform("linux")]
public sealed class LinuxProgramsTests : IDisposable
{
    private readonly string _steam = Directory.CreateTempSubdirectory("phylum-test-").FullName;

    public LinuxProgramsTests() => AddProgram("Proton 10.0/proton", """
        read -r line; echo "$1|$2|$3|$line|$STEAM_COMPAT_DATA_PATH"
        """);

    public void Dispose() => Directory.Delete(_steam, recursive: true);

    [ShellFact]
    public async Task Our_line_reaches_the_game_inside_the_runtime()
    {
        File.WriteAllText(In("Proton 10.0/toolmanifest.vdf"), "\"manifest\"\n{\n  \"require_tool_appid\" \"4183110\"\n}");
        File.WriteAllText(Path.Combine(_steam, "steamapps", "appmanifest_4183110.acf"), "\"AppState\"\n{\n\t\"installdir\"\t\t\"Runtime 4\"\n}");
        // As the real one does: no input, and only the number it was told to hand on
        AddProgram("Runtime 4/run", """
            [ "$1 $2" = "--pass-fd=5 --" ] || exit 1
            shift 2; echo in the runtime; exec "$@" < /dev/null
            """);

        Assert.Equal($"in the runtime\nruninprefix|/our folder/PhylumStart.exe|Z:\\game\\DarksporeBin\\Darkspore.exe|account ticket|{Home}\n", await RunAsync());
    }

    [ShellFact]
    public async Task Without_the_runtime_the_system_has_to_do() =>
        Assert.Equal($"runinprefix|/our folder/PhylumStart.exe|Z:\\game\\DarksporeBin\\Darkspore.exe|account ticket|{Home}\n", await RunAsync());

    private string Home => Path.Combine(_steam, "home");

    private async Task<string> RunAsync()
    {
        var start = new LinuxPrograms(new SteamLibraries(new OneSteam(_steam))).WindowsProgram("/our folder/PhylumStart.exe", "/game/DarksporeBin/Darkspore.exe", Home, "/more data")!;
        Assert.Equal(["/more data"], start.Environment["STEAM_COMPAT_MOUNTS"]!.Split(':').Where(mount => mount.StartsWith("/more", StringComparison.Ordinal)));
        (start.RedirectStandardInput, start.RedirectStandardOutput) = (true, true);
        using var process = Process.Start(start)!;
        await process.StandardInput.WriteAsync("account ticket\n");
        await process.StandardInput.FlushAsync();
        var output = await process.StandardOutput.ReadToEndAsync().WaitAsync(TimeSpan.FromSeconds(20));
        await process.WaitForExitAsync();
        return output;
    }

    private string In(string path) => Path.Combine(_steam, "steamapps", "common", path);

    private void AddProgram(string path, string script)
    {
        Directory.CreateDirectory(Path.GetDirectoryName(In(path))!);
        File.WriteAllText(In(path), "#!/bin/sh\n" + script + "\n");
        if (!OperatingSystem.IsWindows())
        {
            File.SetUnixFileMode(In(path), UnixFileMode.UserRead | UnixFileMode.UserWrite | UnixFileMode.UserExecute);
        }
    }
}
