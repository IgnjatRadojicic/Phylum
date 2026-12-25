using System.Diagnostics;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Infrastructure.Playing;

/// <summary>Talks to the server through its standard input (docs/signin.md). Nobody else can write or read there.</summary>
internal sealed class ServerSession(Process process, ServerPorts ports, IDisposable savesLock, TimeSpan saveTime) : IServerSession
{
    /// <summary>
    /// The server does not say when it has read a line. Without a pause, the game can use its ticket before the server
    /// knows it, and is refused: often there was less than a millisecond between the two.
    /// </summary>
    private static readonly TimeSpan ReadingTime = TimeSpan.FromMilliseconds(250);

    private readonly SemaphoreSlim _oneLine = new(1);
    private bool? _endedWell;

    public ServerPorts Ports => ports;

    public async Task AdmitAsync(Profile profile, SignInTicket ticket)
    {
        await TellAsync(FormattableString.Invariant($"picture {profile.Save.Value} {profile.Picture?.Number ?? 0}"));
        await TellAsync(FormattableString.Invariant($"ticket {profile.Save.Value} {ticket.Value} {SignInTicket.Validity.TotalSeconds:0} {profile.Name.Value}"));
        await Task.Delay(ReadingTime);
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
