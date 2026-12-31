using System.Diagnostics;
using System.Net;
using System.Net.Sockets;
using System.Security.Cryptography;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Domain.Profiles;
using Phylum.Launcher.Infrastructure.Friends;

namespace Phylum.Launcher.Infrastructure.Playing;

/// <summary>Talks to the server through its standard input (docs/signin.md). Nobody else can write or read there.</summary>
internal sealed class ServerSession(Process process, ServerPorts ports, string folder, IDisposable savesLock, TimeSpan saveTime) : IServerSession
{
    /// <summary>
    /// The server does not say when it has read a line. Without a pause, the game can use its ticket before the server
    /// knows it, and is refused: often there was less than a millisecond between the two.
    /// </summary>
    private static readonly TimeSpan ReadingTime = TimeSpan.FromMilliseconds(250);

    private static readonly TimeSpan AskTime = TimeSpan.FromSeconds(10), AnswerTime = TimeSpan.FromSeconds(10);

    private readonly SemaphoreSlim _oneLine = new(1);
    private readonly Task _ended = process.WaitForExitAsync();
    private bool? _endedWell;

    public ServerPorts Ports => ports;

    public Task Ended => _ended;

    public async Task<bool> AnswersAsync(CancellationToken cancellation)
    {
        using var time = CancellationTokenSource.CreateLinkedTokenSource(cancellation);
        time.CancelAfter(AnswerTime);
        try
        {
            // The system takes the connection even if the server hangs, so it has to say something. The same thread signs the players in
            using var connection = new TcpClient();
            await connection.ConnectAsync(IPAddress.Loopback, ports.Web, time.Token);
            await connection.GetStream().WriteAsync("GET /alive HTTP/1.1\r\nHost: 127.0.0.1\r\nConnection: close\r\n\r\n"u8.ToArray(), time.Token);
            return await connection.GetStream().ReadAsync(new byte[1], time.Token) > 0;
        }
        catch (Exception fault) when (fault is SocketException or IOException || fault is OperationCanceledException && !cancellation.IsCancellationRequested)
        {
            return false;
        }
    }

    public void Kill()
    {
        try
        {
            process.Kill(entireProcessTree: true);
        }
        catch (InvalidOperationException)
        {
            // It has just ended
        }
    }

    public IGuestLine OpenLine(IPAddress from) => new LocalLine(ports, from);

    public async Task AdmitAsync(Player player, SignInTicket ticket)
    {
        await TellAsync(FormattableString.Invariant($"picture {player.Save.Value} {player.Picture?.Number ?? 0}"));
        await TellAsync(FormattableString.Invariant($"items {player.Save.Value} {(player.ShowsNewItems ? 1 : 0)}"));
        await TellAsync(FormattableString.Invariant($"ticket {player.Save.Value} {ticket.Value} {SignInTicket.Validity.TotalSeconds:0} {player.Name.Value}"));
        await Task.Delay(ReadingTime);
    }

    public Task MuteAsync(SaveKey save, TimeSpan? length) =>
        TellAsync(FormattableString.Invariant($"mute {save.Value} {Math.Clamp(Math.Ceiling(length?.TotalSeconds ?? 0), 0, uint.MaxValue):0}"));

    public async Task SayAsync(string text)
    {
        if (Announcement.Clean(text) is { Length: > 0 } clean)
        {
            await TellAsync("say " + clean);
        }
    }

    public async Task<bool> ReleaseAsync(SaveKey save, CancellationToken cancellation)
    {
        return await AskAsync(answer => $"release {save.Value} {answer}", cancellation) is not null;
    }

    public async Task<ChangeAnswer?> ChangeAsync(SaveKey save, AccountChange change, CancellationToken cancellation)
    {
        var what = change.Kind switch
        {
            ChangeKind.GiveHero => FormattableString.Invariant($"give-hero {change.What}"),
            ChangeKind.TakeHero => FormattableString.Invariant($"take-hero {change.What}"),
            ChangeKind.GiveItem => FormattableString.Invariant($"give-item {change.What} {change.Level} {change.Rarity}"),
            ChangeKind.TakeItem => FormattableString.Invariant($"take-item {change.What}"),
            ChangeKind.GiveNamedItem => FormattableString.Invariant($"give-named {change.What} {change.Level} {change.Rarity}"),
            ChangeKind.GiveHeroPick => "give-pick",
            _ => throw new ArgumentOutOfRangeException(nameof(change), change.Kind, null),
        };
        return await AskAsync(answer => $"change {save.Value} {answer} {change.Number} {what} {Announcement.Clean(change.Text)}", cancellation) switch
        {
            "done" => ChangeAnswer.Done,
            "later" => ChangeAnswer.Later,
            "worn" => ChangeAnswer.Worn,
            "last" => ChangeAnswer.Last,
            "not-there" => ChangeAnswer.NotThere,
            "owned" => ChangeAnswer.Owned,
            "full" => ChangeAnswer.Full,
            "unknown" => ChangeAnswer.Unknown,
            _ => null,
        };
    }

    /// <param name="order">With the name of the file that the server answers in.</param>
    /// <returns>What it says there, or null if it did not answer in time.</returns>
    private async Task<string?> AskAsync(Func<string, string> order, CancellationToken cancellation)
    {
        var answer = RandomNumberGenerator.GetHexString(32, lowercase: true);
        var path = Path.Combine(folder, "storage", "released", answer);
        await TellAsync(order(answer));
        for (var watch = Stopwatch.StartNew(); watch.Elapsed < AskTime && !process.HasExited;)
        {
            if (File.Exists(path))
            {
                var said = (await File.ReadAllTextAsync(path, cancellation)).Trim();
                File.Delete(path);
                return said;
            }
            await Task.Delay(50, cancellation);
        }
        return null;
    }

    public async Task<bool> StopAsync()
    {
        if (_endedWell is null)
        {
            await TellAsync("stop");
            _endedWell = await process.EndWithinAsync(saveTime) && process.ExitCode == 0;
        }
        return _endedWell.Value;
    }

    public async ValueTask DisposeAsync()
    {
        await StopAsync();
        process.Dispose();
        savesLock.Dispose();
        _oneLine.Dispose();
    }

    private async Task TellAsync(string line)
    {
        await _oneLine.WaitAsync();
        try
        {
            await process.StandardInput.WriteAsync($"{line}\n");
            await process.StandardInput.FlushAsync();
        }
        catch (IOException)
        {
            // The server is gone. StopAsync tells so
        }
        finally
        {
            _oneLine.Release();
        }
    }
}
