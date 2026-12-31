using System.Diagnostics;

namespace Phylum.Launcher.Infrastructure.Playing;

/// <summary>Starting and ending other programs, as far as Windows and Linux differ in it.</summary>
public interface IPlatformPrograms
{
    /// <summary>The server's file name.</summary>
    string ServerName { get; }

    /// <summary>How to run the server without a window of its own. Its output must not depend on the launcher.</summary>
    ProcessStartInfo Server(string program, string log);

    /// <summary>How to run a Windows program with one file to work on, or null if this computer cannot.</summary>
    /// <param name="home">A folder for what it takes to run it.</param>
    /// <param name="folder">One more folder that it reads.</param>
    ProcessStartInfo? WindowsProgram(string program, string file, string home, string folder);

    /// <summary>A folder of this computer as a Windows program that we start has to call it.</summary>
    string WindowsPath(string folder);

    /// <summary>Asks a program that has no window to end in good order, as Ctrl+C does.</summary>
    void AskToEnd(Process process);
}
