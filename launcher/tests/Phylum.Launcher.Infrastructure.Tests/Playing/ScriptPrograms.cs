using System.Diagnostics;
using Phylum.Launcher.Infrastructure.Playing;

namespace Phylum.Launcher.Infrastructure.Tests.Playing;

/// <summary>Runs a shell script in place of the game.</summary>
internal sealed class ScriptPrograms : IPlatformPrograms
{
    /// <summary>Null stands for a computer that cannot run Windows programs.</summary>
    public string? Game { get; set; }

    public string ServerName => "recap_server";

    public ProcessStartInfo Server(string program, string log) => throw new NotSupportedException();

    public string WindowsPath(string folder) => folder;

    public ProcessStartInfo? WindowsProgram(string program, string file, string home, string folder) =>
        Game is { } script ? new ProcessStartInfo("/bin/sh", ["-c", script]) : null;

    public void AskToEnd(Process process) => throw new NotSupportedException();
}

/// <summary>A test that needs a Unix shell.</summary>
internal sealed class ShellFactAttribute : FactAttribute
{
    public ShellFactAttribute() => Skip = OperatingSystem.IsWindows() ? "Needs a Unix shell" : null;
}
