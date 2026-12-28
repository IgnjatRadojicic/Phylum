using System.Net;

namespace Phylum.Launcher.Quic;

/// <summary>
/// How many may be at the door at once who have not shown yet who they are. Anybody can knock, as fast as they like. So some places are only
/// for addresses from which a player was let in lately: a crowd of strangers must not keep them out.
/// </summary>
internal sealed class KnockLimit
{
    internal const int Most = 64, MostFromOnePlace = 4, KeptForKnown = 16;

    private readonly Lock _gate = new();
    private readonly Dictionary<IPAddress, int> _knocking = [];
    private int _all;

    /// <returns>False if they have to be turned away.</returns>
    public bool TryBegin(IPAddress from, bool isKnown)
    {
        lock (_gate)
        {
            var before = _knocking.GetValueOrDefault(from);
            if (before >= MostFromOnePlace || _all >= (isKnown ? Most : Most - KeptForKnown))
            {
                return false;
            }
            _knocking[from] = before + 1;
            ++_all;
            return true;
        }
    }

    public void End(IPAddress from)
    {
        lock (_gate)
        {
            --_all;
            if (--_knocking[from] == 0)
            {
                _knocking.Remove(from);
            }
        }
    }
}
