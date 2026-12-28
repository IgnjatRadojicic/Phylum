using System.Diagnostics;
using System.Net;
using System.Net.Sockets;
using Microsoft.Extensions.Logging;
using Phylum.Launcher.Application.Common;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Infrastructure.Logs;

namespace Phylum.Launcher.Infrastructure.Playing;

/// <summary>
/// Runs the server that came with the launcher, as a copy in the launcher's server folder. The launcher's own folder is
/// not there to stay: an update replaces it, and on Linux it goes when the launcher ends. The server may go on longer.
/// </summary>
internal sealed partial class GameServer(ServerSize size, ServerRules rules, ProgramPlace place, LauncherFolders folders, SavesLock saves, LeftoverServers leftovers, IPlatformPrograms platform, ILogger<GameServer> logger) : IGameServer
{
    private static readonly TimeSpan StartTime = TimeSpan.FromSeconds(30), SaveTime = TimeSpan.FromSeconds(60);

    private readonly string _source = Path.Combine(folders.Programs, "server");
    private readonly string _program = Path.Combine(place.IsCopied ? folders.Server : Path.Combine(folders.Programs, "server"), platform.ServerName);

    public async Task<Result<IServerSession, PlayError>> StartAsync(CancellationToken cancellation)
    {
        if (!File.Exists(Path.Combine(_source, platform.ServerName)))
        {
            LogMissing(_source);
            return PlayError.ProgramsMissing;
        }
        if (saves.TryTake() is not { } savesLock)
        {
            return PlayError.AlreadyPlaying;
        }
        try
        {
            await leftovers.CloseAsync(cancellation);
            if (place.IsCopied)
            {
                FolderCopy.Update(_source, folders.Server);
            }
            var ports = ServerConfig.Write(Path.Combine(folders.Server, "config.xml"), size, rules);
            if (Launch() is { } process)
            {
                var session = new ServerSession(process, ports, folders.Server, savesLock, SaveTime);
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

    private Process? Launch()
    {
        var start = platform.Server(_program, LogFile.StartNew(folders.Logs, "server"));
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

    [LoggerMessage(LogLevel.Error, "The server is not in {Path}")]
    private partial void LogMissing(string path);

    [LoggerMessage(LogLevel.Error, "The server cannot be started")]
    private partial void LogCannotStart(Exception fault);

    [LoggerMessage(LogLevel.Error, "The server did not open its ports. Exit code: {ExitCode}")]
    private partial void LogNotReady(int? exitCode);
}
