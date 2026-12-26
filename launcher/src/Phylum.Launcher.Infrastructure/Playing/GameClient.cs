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

    public async Task<PlayError?> RunAsync(GameInstallation game, ServerPorts ports, SaveKey account, Func<Task<SignInTicket>> newTicket, Action started)
    {
        var source = Path.Combine(folders.Programs, "game");
        if (!File.Exists(Path.Combine(source, Starter)))
        {
            LogMissing(source);
            return PlayError.ProgramsMissing;
        }
        // A copy that stays where it is, for the same reason as the server's
        var helper = Path.Combine(folders.Data, "game");
        FolderCopy.Update(source, helper);
        var start = platform.WindowsProgram(Path.Combine(helper, Starter), Path.Combine(game.Folder, "DarksporeBin", "Darkspore.exe"), Path.Combine(folders.Data, "wine"));
        if (start is null)
        {
            return PlayError.ProtonMissing;
        }
        start.RedirectStandardInput = start.RedirectStandardOutput = start.RedirectStandardError = true;
        start.StandardInputEncoding = new UTF8Encoding(encoderShouldEmitUTF8Identifier: false);
        start.Environment["PHYLUM_PORTS"] = string.Join(',', ports.Changes.Select(change => FormattableString.Invariant($"{change.Key}={change.Value}")));
        using var process = Launch(start);
        if (process is null)
        {
            return PlayError.GameDidNotStart;
        }
        var isReady = false;
        var isOther = false;
        // Proton puts both outputs into the second one
        var reading = Task.WhenAll(ListenAsync(process.StandardOutput), ListenAsync(process.StandardError));
        await process.WaitForExitAsync();
        // What was said last is still under way. But a program of Wine's that stays on may hold the output open
        await reading.WaitAsync(TimeSpan.FromSeconds(2))
            .ConfigureAwait(ConfigureAwaitOptions.SuppressThrowing | ConfigureAwaitOptions.ContinueOnCapturedContext);
        return isOther ? PlayError.OtherGameVersion : isReady ? null : PlayError.GameDidNotStart;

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
                    case "phylum other-game":
                        isOther = true;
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
