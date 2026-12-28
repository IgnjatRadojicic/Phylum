using System.Net;
using System.Net.Sockets;

namespace Phylum.Server.Accounts;

internal enum Newcomer
{
    Fine,

    /// <summary>Too many from their home.</summary>
    TooManyFromThere,

    /// <summary>Too many from everywhere.</summary>
    TooManyInAll,
}

/// <summary>
/// A key costs nothing, so somebody who is banned can come back as somebody new. Not as often as they like, though. Kept only in memory: the
/// addresses of players do not belong in a database.
/// </summary>
internal sealed class NewcomerLimit(TimeProvider clock)
{
    /// <summary>From one home in a day, and new accounts from everywhere in an hour.</summary>
    internal const int MostFromOne = 3, MostInAll = 120;

    private static readonly TimeSpan Day = TimeSpan.FromDays(1), Hour = TimeSpan.FromHours(1);

    private readonly Lock _gate = new();
    private readonly List<(DateTimeOffset At, string From)> _accounts = [], _requests = [];

    /// <summary>Asks for one more account.</summary>
    public Newcomer TakeAccount(IPAddress from) => Take(_accounts, from, MostInAll);

    /// <summary>
    /// Asks for one more place in the list of those who want to join. Not limited in all: else a few could keep everybody else from asking. The
    /// list itself is short.
    /// </summary>
    public Newcomer TakeRequest(IPAddress from) => Take(_requests, from, int.MaxValue);

    private Newcomer Take(List<(DateTimeOffset At, string From)> last, IPAddress from, int mostInAll)
    {
        var home = HomeOf(from);
        lock (_gate)
        {
            var now = clock.GetUtcNow();
            last.RemoveAll(one => now - one.At >= Day);
            if (last.Count(one => one.From == home) >= MostFromOne)
            {
                return Newcomer.TooManyFromThere;
            }
            if (last.Count(one => now - one.At < Hour) >= mostInAll)
            {
                return Newcomer.TooManyInAll;
            }
            last.Add((now, home));
            return Newcomer.Fine;
        }
    }

    /// <summary>With IPv6 a home has not one address but the whole second half of them.</summary>
    private static string HomeOf(IPAddress address)
    {
        var plain = address.IsIPv4MappedToIPv6 ? address.MapToIPv4() : address;
        return plain.AddressFamily == AddressFamily.InterNetworkV6 ? Convert.ToHexString(plain.GetAddressBytes().AsSpan(..8)) : plain.ToString();
    }
}
