using System.Runtime.InteropServices;
using System.Runtime.Versioning;

namespace Phylum.Launcher.Windows;

/// <summary>What Windows has to know so that the launcher can save when the computer shuts down.</summary>
[SupportedOSPlatform("windows")]
public static partial class WindowsShutdown
{
    private const uint First = 0x3FF;

    /// <summary>Windows ends one program after the other. The server has to be there still when it is our turn.</summary>
    public static void ComeFirst() => SetProcessShutdownParameters(First, 0);

    /// <summary>What Windows shows if the player has to wait for us. Has to be called on the window's own thread.</summary>
    public static void Explain(nint window, string reason) => ShutdownBlockReasonCreate(window, reason);

    [LibraryImport("kernel32.dll")]
    [return: MarshalAs(UnmanagedType.Bool)]
    private static partial bool SetProcessShutdownParameters(uint level, uint flags);

    [LibraryImport("user32.dll", StringMarshalling = StringMarshalling.Utf16)]
    [return: MarshalAs(UnmanagedType.Bool)]
    private static partial bool ShutdownBlockReasonCreate(nint window, string reason);
}
