using System.Net;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Server;

/// <summary>
/// The game server as the door sees it: always the same one, although after a crash it is another program. So the door and
/// its codes stay as they are.
/// </summary>
internal sealed class LastingSession(IServerSession first) : IServerSession
{
    private volatile IServerSession _now = first;

    public ServerPorts Ports { get; } = first.Ports;

    public Task Ended => _now.Ended;

    public Task<bool> AnswersAsync(CancellationToken cancellation) => _now.AnswersAsync(cancellation);

    public void Kill() => _now.Kill();

    /// <returns>False if it has other ports: the players' launchers know only the ones from before.</returns>
    public bool TryReplace(IServerSession next)
    {
        var (old, now) = (Ports, next.Ports);
        if (old.Web != now.Web || old.Redirector != now.Redirector || old.Quality != now.Quality
            || !old.Connections.SequenceEqual(now.Connections) || !old.Levels.SequenceEqual(now.Levels))
        {
            return false;
        }
        _now = next;
        return true;
    }

    public IGuestLine OpenLine(IPAddress from) => _now.OpenLine(from);

    public Task AdmitAsync(Player player, SignInTicket ticket) => _now.AdmitAsync(player, ticket);

    public Task MuteAsync(SaveKey save, TimeSpan? length) => _now.MuteAsync(save, length);

    public Task<bool> ReleaseAsync(SaveKey save, CancellationToken cancellation) => _now.ReleaseAsync(save, cancellation);

    public Task<bool> StopAsync() => _now.StopAsync();

    public ValueTask DisposeAsync() => _now.DisposeAsync();
}
