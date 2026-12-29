namespace Phylum.Fleets;

/// <summary>So many a minute, and no more. For lines in the door's log that a fleet can cause: one that was broken into could push out those that show it.</summary>
internal sealed class Quota(int mostInAMinute = 20)
{
    private readonly Lock _gate = new();
    private long _since = Environment.TickCount64;
    private int _taken;

    public bool TryTake()
    {
        lock (_gate)
        {
            if (Environment.TickCount64 - _since > TimeSpan.FromMinutes(1).TotalMilliseconds)
            {
                (_since, _taken) = (Environment.TickCount64, 0);
            }
            return _taken < mostInAMinute && ++_taken <= mostInAMinute;
        }
    }
}
