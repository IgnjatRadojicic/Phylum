using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Runtime.Versioning;
using Phylum.Launcher.Infrastructure.Playing;

namespace Phylum.Launcher.Windows;

[SupportedOSPlatform("windows")]
internal sealed partial class WindowsPrograms : IPlatformPrograms
{
    private const uint ControlC = 0;

    public string ServerName => "recap_server.exe";

    // Without a window it still has a console, which AskToEnd needs. It writes there, so there is no log file
    public ProcessStartInfo Server(string program, string log) => new(program, ["--launcher"]) { CreateNoWindow = true };

    public ProcessStartInfo? WindowsProgram(string program, string file, string home) => new(program, [file]);

    /// <summary>Ctrl+C goes to everyone on a console, so the launcher joins the server's for a moment and ignores it.</summary>
    public void AskToEnd(Process process)
    {
        FreeConsole();
        if (AttachConsole((uint)process.Id))
        {
            SetConsoleCtrlHandler(0, ignore: true);
            GenerateConsoleCtrlEvent(ControlC, 0);
            FreeConsole();
        }
    }

    [LibraryImport("kernel32.dll")]
    [return: MarshalAs(UnmanagedType.Bool)]
    private static partial bool AttachConsole(uint process);

    [LibraryImport("kernel32.dll")]
    [return: MarshalAs(UnmanagedType.Bool)]
    private static partial bool FreeConsole();

    [LibraryImport("kernel32.dll")]
    [return: MarshalAs(UnmanagedType.Bool)]
    private static partial bool SetConsoleCtrlHandler(nint handler, [MarshalAs(UnmanagedType.Bool)] bool ignore);

    [LibraryImport("kernel32.dll")]
    [return: MarshalAs(UnmanagedType.Bool)]
    private static partial bool GenerateConsoleCtrlEvent(uint signal, uint group);
}
