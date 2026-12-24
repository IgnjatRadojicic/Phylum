using System.Diagnostics;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Infrastructure.Playing;

/// <summary>Talks to the server through its standard input (docs/signin.md). Nobody else can write or read there.</summary>
internal sealed class ServerSession(Process process, ServerPorts ports, IDisposable savesLock, TimeSpan saveTime) : IServerSession
{
    private readonly SemaphoreSlim _oneLine = new(1);
    private bool? _endedWell;

    public ServerPorts Ports => ports;

    public Task AdmitAsync(Profile profile, SignInTicket ticket) =>
        TellAsync(FormattableString.Invariant($"ticket {profile.Save.Value} {ticket.Value} {SignInTicket.Validity.TotalSeconds:0} {profile.Name.Value}"));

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
