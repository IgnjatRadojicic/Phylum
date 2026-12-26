namespace Phylum.Server;

/// <summary>How long to wait before the game server is started again: hardly at all after one crash, longer if it does not stop crashing.</summary>
internal sealed class Restarts(TimeProvider clock)
{
    private static readonly TimeSpan[] Waits = [TimeSpan.FromSeconds(1), TimeSpan.FromSeconds(5), TimeSpan.FromSeconds(30), TimeSpan.FromMinutes(2)];

    /// <summary>Whoever ran this long was well. The next crash is a first one again.</summary>
    private static readonly TimeSpan WellAfter = TimeSpan.FromMinutes(10);

    private int _crashes;
    private long _started = clock.GetTimestamp();

    public void Started() => _started = clock.GetTimestamp();

    public TimeSpan NextWait()
    {
        if (clock.GetElapsedTime(_started) >= WellAfter)
        {
            _crashes = 0;
        }
        _started = clock.GetTimestamp();  // That run is over. A start that fails must not count as going on with it
        return Waits[Math.Min(_crashes++, Waits.Length - 1)];
    }
}
