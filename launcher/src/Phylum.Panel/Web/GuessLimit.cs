using System.Net;
using System.Net.Sockets;

namespace Phylum.Panel.Web;

/// <summary>
/// How often somebody on the internet may be wrong. Were the account to close after a few wrong passwords, everybody
/// could keep the host out that way, just by knowing the name. So here it is the caller who has to wait, and an account only after so many that
/// it cannot be one person. On the server's own computer, where a moderator with SSH comes from as well, nobody is refused: only it goes slower and slower.
/// </summary>
internal sealed class GuessLimit(TimeProvider clock)
{
    private static readonly TimeSpan CallersWait = TimeSpan.FromMinutes(15), AccountsWait = TimeSpan.FromHours(1);

    /// <summary>All callers together. Each password that is looked at costs the processor a third of a second.</summary>
    private const int FreeOnes = 3, MostOfACaller = 8, MostOfAnAccount = 100, MostInAMinute = 60, MostRemembered = 20_000;

    private readonly Lock _gate = new();
    private readonly Dictionary<string, (int Wrong, DateTimeOffset Until)> _seen = [];
    private (int Count, DateTimeOffset Until) _minute;

    /// <summary>Asks before anything is looked at, so that whoever has to wait costs nothing. Counts as wrong until <see cref="WasRight"/>.</summary>
    /// <param name="account">What they call themselves. Null for a link.</param>
    /// <param name="known">Which browser it is, if somebody has signed in there before (<see cref="KnownBrowser"/>).</param>
    public bool MayTry(IPAddress? caller, string? account, string? known = null)
    {
        var now = clock.GetUtcNow();
        lock (_gate)
        {
            if (known is not null)
            {
                var browser = "with " + known;
                if (WrongOf(browser, now) >= MostOfACaller)
                {
                    return false;
                }
                Count(browser, now, CallersWait);
                return true;
            }
            if (now >= _minute.Until)
            {
                _minute = (0, now + TimeSpan.FromMinutes(1));
            }
            var (home, name) = (KeyOf(caller), KeyOf(account));
            if (_minute.Count >= MostInAMinute || WrongOf(home, now) >= MostOfACaller || name is not null && WrongOf(name, now) >= MostOfAnAccount)
            {
                return false;
            }
            ++_minute.Count;
            Count(home, now, CallersWait);
            if (name is not null)
            {
                Count(name, now, AccountsWait);
            }
            return true;
        }
    }

    public void WasRight(IPAddress? caller, string? account, string? known = null)
    {
        lock (_gate)
        {
            if (known is not null)
            {
                _seen.Remove("with " + known);
                return;
            }
            _seen.Remove(KeyOf(caller));
            if (KeyOf(account) is { } name && _seen.TryGetValue(name, out var seen))
            {
                _seen[name] = (seen.Wrong - 1, seen.Until);  // Not all of them: somebody else may be at it right now
            }
        }
    }

    /// <summary>For the way in on the server's own computer: how long the answer to a wrong password takes.</summary>
    public TimeSpan WaitAfterWrong(string account)
    {
        lock (_gate)
        {
            var (key, now) = ("here " + KeyOf(account), clock.GetUtcNow());
            Count(key, now, CallersWait);
            return TimeSpan.FromSeconds(Math.Clamp(WrongOf(key, now) - FreeOnes, 0, 5));
        }
    }

    private int WrongOf(string key, DateTimeOffset now) => _seen.TryGetValue(key, out var seen) && now < seen.Until ? seen.Wrong : 0;

    private void Count(string key, DateTimeOffset now, TimeSpan wait)
    {
        if (_seen.Count >= MostRemembered)
        {
            foreach (var old in _seen.Where(one => now >= one.Value.Until).Select(one => one.Key).ToList())
            {
                _seen.Remove(old);
            }
            if (_seen.Count >= MostRemembered)
            {
                _seen.Clear();  // So many callers at once are an attack, and then the limit for a minute holds
            }
        }
        _seen[key] = _seen.TryGetValue(key, out var seen) && now < seen.Until ? (seen.Wrong + 1, seen.Until) : (1, now + wait);
    }

    /// <summary>Of the new kind of address somebody has more than anybody can count: all with the same first half are one home.</summary>
    private static string KeyOf(IPAddress? caller)
    {
        if (caller is { IsIPv4MappedToIPv6: true })
        {
            caller = caller.MapToIPv4();
        }
        return caller is { AddressFamily: AddressFamily.InterNetworkV6 } ? "from " + Convert.ToHexString(caller.GetAddressBytes().AsSpan(..8)) : "from " + caller;
    }

    private static string? KeyOf(string? account) => account is null ? null : "as " + account.Trim().ToUpperInvariant()[..Math.Min(account.Trim().Length, 64)];
}
