using System.Collections.Concurrent;
using System.Net;

namespace Phylum.Launcher.Infrastructure.Friends;

/// <summary>
/// From where players were let in lately. Only in memory, and not for long: whose address it is does not matter here, and nobody else needs to
/// know. An address proves nothing, so it opens no door. It only keeps a place in front of it.
/// </summary>
internal sealed class LatelyIn(TimeProvider clock)
{
    internal const int Most = 10_000;
    internal static readonly TimeSpan Lately = TimeSpan.FromDays(14);

    private readonly ConcurrentDictionary<IPAddress, DateTimeOffset> _last = [];

    public void Add(IPAddress from)
    {
        var now = clock.GetUtcNow();
        _last[from] = now;
        if (_last.Count > Most)
        {
            foreach (var (address, _) in _last.OrderBy(one => one.Value).Take(Most / 10).ToList())
            {
                _last.TryRemove(address, out var _);
            }
        }
    }

    public bool Contains(IPAddress from) => _last.TryGetValue(from, out var at) && clock.GetUtcNow() - at < Lately;
}
