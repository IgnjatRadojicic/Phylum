using System.ComponentModel;
using System.Diagnostics;
using System.Text;
using Microsoft.Extensions.Logging;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Domain.Games;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Infrastructure.Playing;

/// <summary>Starts the game through our own <c>PhylumStart.exe</c>, and answers the hook in it (client_hook).</summary>
internal sealed partial class GameClient(LauncherFolders folders, IPlatformPrograms platform, ILogger<GameClient> logger) : IGameClient
{
    private const string Starter = "PhylumStart.exe";

    private readonly string _source = Path.Combine(folders.Programs, "game");

    // A copy that stays where it is, for the same reason as the server's
    private readonly string _helper = Path.Combine(folders.Data, "game");

    /// <summary>Longer than whoever started it may wait: after a visit that was broken off, the game stays open.</summary>
    private volatile bool _isOpen;

    public PlayError? FindProblem(GameInstallation game)
    {
        if (!File.Exists(Path.Combine(_source, Starter)))
        {
            LogMissing(_source);
            return PlayError.ProgramsMissing;
        }
        return _isOpen ? PlayError.GameIsOpen : StartOf(game) is null ? PlayError.ProtonMissing : null;
    }

    public async Task<PlayError?> RunAsync(GameInstallation game, ServerPorts ports, SaveKey account, bool showsNewItems, Func<Task<SignInTicket>> newTicket, Action started)
    {
        if (FindProblem(game) is { } problem)
        {
            return problem;
        }
        FolderCopy.Update(_source, _helper);
        var start = StartOf(game)!;
        start.RedirectStandardInput = start.RedirectStandardOutput = start.RedirectStandardError = true;
        start.StandardInputEncoding = new UTF8Encoding(encoderShouldEmitUTF8Identifier: false);
        start.Environment["PHYLUM_PORTS"] = Text(ports.Changes);
        start.Environment["PHYLUM_PACKET_PORTS"] = Text(ports.MovedLevels);
        if (showsNewItems)
        {
            start.Environment["PHYLUM_MORE_DATA"] = platform.WindowsPath(folders.MoreGameData);
        }
        using var process = Launch(start);
        if (process is null)
        {
            return PlayError.GameDidNotStart;
        }
        _isOpen = true;
        var (isReady, hasMoreData) = (false, false);
        PlayError? refused = null;
        // Proton puts both outputs into the second one
        var reading = Task.WhenAll(ListenAsync(process.StandardOutput), ListenAsync(process.StandardError));
        await process.WaitForExitAsync();
        _isOpen = false;
        // What was said last is still under way. But a program of Wine's that stays on may hold the output open
        await reading.WaitAsync(TimeSpan.FromSeconds(2))
            .ConfigureAwait(ConfigureAwaitOptions.SuppressThrowing | ConfigureAwaitOptions.ContinueOnCapturedContext);
        if (showsNewItems && isReady && !hasMoreData)
        {
            LogNoMoreData();
        }
        return refused ?? (isReady ? null : PlayError.GameDidNotStart);

        static string Text(IReadOnlyDictionary<int, int> changes) => string.Join(',', changes.Select(change => FormattableString.Invariant($"{change.Key}={change.Value}")));

        async Task ListenAsync(StreamReader output)
        {
            while (await output.ReadLineAsync() is { } line)
            {
                switch (line.Trim())
                {
                    case "phylum ready":
                        isReady = true;
                        started();
                        break;
                    case "phylum more-data":
                        hasMoreData = true;
                        break;
                    case "phylum other-game":
                        refused = PlayError.OtherGameVersion;
                        break;
                    case "phylum already-open":
                        refused = PlayError.GameIsOpen;
                        break;
                    case "phylum ticket?":
                        await AnswerAsync(process, $"{account.Value} {(await newTicket()).Value}\n");
                        break;
                    default:
                        if (!IsAboutFonts(line))
                        {
                            LogOutput(line);
                        }
                        break;
                }
            }
        }
    }

    private ProcessStartInfo? StartOf(GameInstallation game) =>
        platform.WindowsProgram(Path.Combine(_helper, Starter), Path.Combine(game.Folder, "DarksporeBin", "Darkspore.exe"), Path.Combine(folders.Data, "wine"), folders.MoreGameData);

    private static async Task AnswerAsync(Process process, string answer)
    {
        try
        {
            await process.StandardInput.WriteAsync(answer);
            await process.StandardInput.FlushAsync();
        }
        catch (IOException)
        {
            // The game was closed while it signed in
        }
    }

    private Process? Launch(ProcessStartInfo start)
    {
        try
        {
            return Process.Start(start);
        }
        catch (Win32Exception fault)
        {
            LogCannotStart(fault);
            return null;
        }
    }

    [LoggerMessage(LogLevel.Error, "Our helper for the game is not in {Path}")]
    private partial void LogMissing(string path);

    [LoggerMessage(LogLevel.Warning, "The game did not take our packages. New items have no name in it.")]
    private partial void LogNoMoreData();

    [LoggerMessage(LogLevel.Error, "The game cannot be started")]
    private partial void LogCannotStart(Exception fault);

    /// <summary>
    /// The game looks for one of its fonts by a wrong name, on every computer, and tells it in eight lines for each button of
    /// the map. The texts are there all the same. In a log it only looks like a fault, and hides the real ones.
    /// </summary>
    private static bool IsAboutFonts(string line) => AboutFonts.Any(line.TrimStart().StartsWith);

    private static readonly string[] AboutFonts =
        ["Missing font \"", "Searching for font:", "Movie resource:", "Imports  ", ": \"../FontLibrary/", "Exported  ", "Searching GFxFontLib:", "Font not found."];

    [LoggerMessage(LogLevel.Information, "Game: {Line}")]
    private partial void LogOutput(string line);
}
