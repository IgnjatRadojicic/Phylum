using System.Diagnostics;
using System.Net;
using System.Net.Sockets;
using Microsoft.Extensions.Logging;
using Phylum.Launcher.Application.Common;
using Phylum.Launcher.Application.Playing;

namespace Phylum.Launcher.Infrastructure.Playing;

/// <summary>Runs the server that came with the launcher, in the launcher's server folder.</summary>
internal sealed partial class GameServer(LauncherFolders folders, IPlatformPrograms platform, ILogger<GameServer> logger) : IGameServer
{
    private static readonly TimeSpan StartTime = TimeSpan.FromSeconds(30), SaveTime = TimeSpan.FromSeconds(60);

    private readonly string _program = Path.Combine(folders.Programs, "server", platform.ServerName);

    public async Task<Result<IServerSession, PlayError>> StartAsync(CancellationToken cancellation)
    {
        if (!File.Exists(_program))
        {
            LogMissing(_program);
            return PlayError.ProgramsMissing;
        }
        Directory.CreateDirectory(folders.Saves);  // The server cannot make a new account without it
        Directory.CreateDirectory(folders.Logs);
        if (LockSaves() is not { } savesLock)
        {
            return PlayError.AlreadyPlaying;
        }
        try
        {
            await CloseLeftoversAsync(cancellation);
            FolderCopy.Update(Path.Combine(folders.Programs, "server", "data"), Path.Combine(folders.Server, "data"));
            var ports = ServerConfig.Write(Path.Combine(folders.Server, "config.xml"));
            if (Launch() is { } process)
            {
                var session = new ServerSession(process, ports, savesLock, SaveTime);
                savesLock = null;  // The session's from here on
                var isReady = false;
                try
                {
                    isReady = await IsReadyAsync(process, ports, cancellation);
                    if (isReady)
                    {
                        return session;
                    }
                    LogNotReady(process.HasExited ? process.ExitCode : null);
                }
                finally
                {
                    if (!isReady)
                    {
                        await session.DisposeAsync();
                    }
                }
            }
            return PlayError.ServerDidNotStart;
        }
        finally
        {
            savesLock?.Dispose();
        }
    }

    /// <summary>Two servers on the same saves would overwrite each other's progress. The lock ends with the launcher.</summary>
    private FileStream? LockSaves()
    {
        try
        {
            return new FileStream(Path.Combine(folders.Server, "playing.lock"), FileMode.OpenOrCreate, FileAccess.ReadWrite, FileShare.None);
        }
        catch (IOException)
        {
            return null;
        }
    }

    /// <summary>A launcher that crashed leaves its server running, so that the game could go on. Now it has to save and end.</summary>
    private async Task CloseLeftoversAsync(CancellationToken cancellation)
    {
        foreach (var process in Process.GetProcesses())
        {
            using (process)
            {
                if (!IsOurs(process))
                {
                    continue;
                }
                LogLeftover(process.Id);
                platform.AskToEnd(process);
                await process.EndWithinAsync(SaveTime, cancellation);
            }
        }
    }

    // By its file, not its name: another recap_server on this computer is none of our business
    private bool IsOurs(Process process)
    {
        try
        {
            return process.ProcessName.StartsWith("recap_server", StringComparison.Ordinal)
                && string.Equals(process.MainModule?.FileName, _program, OperatingSystem.IsWindows() ? StringComparison.OrdinalIgnoreCase : StringComparison.Ordinal);
        }
        catch (Exception fault) when (fault is InvalidOperationException or System.ComponentModel.Win32Exception)
        {
            return false;  // Ended just now, or another user's
        }
    }

    private Process? Launch()
    {
        var start = platform.Server(_program, Path.Combine(folders.Logs, "server.log"));
        start.WorkingDirectory = folders.Server;
        start.RedirectStandardInput = true;
        start.StandardInputEncoding = new System.Text.UTF8Encoding(encoderShouldEmitUTF8Identifier: false);
        try
        {
            return Process.Start(start);
        }
        catch (System.ComponentModel.Win32Exception fault)
        {
            LogCannotStart(fault);
            return null;
        }
    }

    /// <summary>The web port is among the last that the server opens.</summary>
    private static async Task<bool> IsReadyAsync(Process process, ServerPorts ports, CancellationToken cancellation)
    {
        var watch = Stopwatch.StartNew();
        while (!process.HasExited && watch.Elapsed < StartTime)
        {
            try
            {
                using var probe = new TcpClient();
                await probe.ConnectAsync(IPAddress.Loopback, ports.Web, cancellation);
                return true;
            }
            catch (SocketException)
            {
                await Task.Delay(100, cancellation);
            }
        }
        return false;
    }

    [LoggerMessage(LogLevel.Error, "The server is not at {Path}")]
    private partial void LogMissing(string path);

    [LoggerMessage(LogLevel.Error, "The server cannot be started")]
    private partial void LogCannotStart(Exception fault);

    [LoggerMessage(LogLevel.Error, "The server did not open its ports. Exit code: {ExitCode}")]
    private partial void LogNotReady(int? exitCode);

    [LoggerMessage(LogLevel.Warning, "Closing a server that was left running, process {Id}")]
    private partial void LogLeftover(int id);
}
