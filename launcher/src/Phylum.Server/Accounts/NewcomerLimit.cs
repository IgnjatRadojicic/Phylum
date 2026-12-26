using System.Net;
using System.Net.Sockets;

namespace Phylum.Server.Accounts;

/// <summary>
/// A key costs nothing, so somebody who is banned can come back as somebody new. Not as often as they like, though. Kept only in memory: the
/// addresses of players do not belong in a database.
/// </summary>
internal sealed class NewcomerLimit(TimeProvider clock)
{
    /// <summary>From one home in a day, and from everywhere in an hour.</summary>
    internal const int MostFromOne = 3, MostInAll = 60;

    private static readonly TimeSpan Day = TimeSpan.FromDays(1), Hour = TimeSpan.FromHours(1);

    private readonly Lock _gate = new();
    private readonly List<(DateTimeOffset At, string From)> _last = [];

    /// <returns>False if there were too many already.</returns>
    public bool TryTake(IPAddress from)
    {
        var home = HomeOf(from);
        lock (_gate)
        {
            var now = clock.GetUtcNow();
            _last.RemoveAll(one => now - one.At >= Day);
            if (_last.Count(one => one.From == home) >= MostFromOne || _last.Count(one => now - one.At < Hour) >= MostInAll)
            {
                return false;
            }
            _last.Add((now, home));
            return true;
        }
    }

    /// <summary>With IPv6 a home has not one address but the whole second half of them.</summary>
    private static string HomeOf(IPAddress address)
    {
        var plain = address.IsIPv4MappedToIPv6 ? address.MapToIPv4() : address;
        return plain.AddressFamily == AddressFamily.InterNetworkV6 ? Convert.ToHexString(plain.GetAddressBytes().AsSpan(..8)) : plain.ToString();
    }
}
