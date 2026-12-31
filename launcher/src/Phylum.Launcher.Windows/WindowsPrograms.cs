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

    // Without a window it still has a console, which AskToEnd needs. The command line puts the output into the file.
    // Through a pipe to the launcher, the server could not write any more once the launcher is gone
    public ProcessStartInfo Server(string program, string log)
    {
        // A new program takes over whether we ignore Ctrl+C. AskToEnd may have made us, and this one has to hear it
        SetConsoleCtrlHandler(0, ignore: false);
        return new("cmd.exe", $"""/d /s /c ""{program}" --launcher > "{log}" 2>&1" """) { CreateNoWindow = true };
    }

    public ProcessStartInfo? WindowsProgram(string program, string file, string home, string folder) => new(program, [file]);

    public string WindowsPath(string folder) => folder;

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
