using System.Globalization;
using Microsoft.Extensions.Logging;
using Phylum.Launcher.Application.Friends;
using Phylum.Launcher.Domain.Friends;
using Phylum.Launcher.Domain.Servers;
using Phylum.Server.Accounts;

namespace Phylum.Server;

/// <summary>What the admin can tell the server to do, and what it answers.</summary>
internal sealed partial class Orders(OpenedDoor opened, AccountAdmin accounts, ServerIdentity identity, ServerOptions options, TimeProvider clock, ILogger<Orders> logger)
{
    /// <param name="order">As typed: the order first, then what it needs.</param>
    public async Task<string> DoAsync(IReadOnlyList<string> order, CancellationToken cancellation)
    {
        if (opened.Now is not { } door)
        {
            return "The server is not open yet. Try again in a moment.";
        }
        return order switch
        {
            ["address"] => await AddressAsync(door, cancellation),
            ["invite"] => (await door.InviteAsync(cancellation)).ToCode(),
            ["who"] => List(door.Visitors.Select(visitor => visitor.Name.Value).Order(StringComparer.OrdinalIgnoreCase), "Nobody is here."),
            ["waiting"] => List((await accounts.WaitingAsync(cancellation)).Select(one => $"{one.Number,5}  {one.Name}  ({Since(one.AskedAt)})"), "Nobody waits."),
            ["players"] => List((await accounts.PlayersAsync(cancellation)).Select(Describe), "Nobody has played here yet."),
            ["allow", _, ..] => await AllowAsync(NameIn(order), cancellation),
            ["remove", _, ..] => await RemoveAsync(door, NameIn(order), cancellation),
            ["ban", _, _, ..] => await BanAsync(door, order, cancellation),
            ["unban", _, ..] => await accounts.UnbanAsync(NameIn(order), cancellation) is null ? Unknown(NameIn(order)) : $"{NameIn(order)} is no longer banned.",
            _ => "There is no such order.",
        };
    }

    private async Task<string> AddressAsync(IOpenDoor door, CancellationToken cancellation)
    {
        var me = KeyFingerprint.Of((await identity.GetAsync(cancellation)).Key.PublicKey.Span);
        return ServerAddress.TryCreate(options.Address ?? door.Outside?.Address.ToString(), door.Port, me, out var address)
            ? address.ToString()
            : "The server does not know its own address. Write it into the settings as \"Address\".";
    }

    private async Task<string> AllowAsync(string who, CancellationToken cancellation)
    {
        var done = await accounts.AllowAsync(who, cancellation);
        if (done.Result == AllowResult.Done)
        {
            LogAllowed(done.Name);
        }
        return done.Result switch
        {
            AllowResult.Done => $"{done.Name} can join now.",
            AllowResult.SeveralHaveThisName => $"More than one player goes by {who}. Use the number that \"waiting\" shows.",
            _ => $"{who} has not asked to join, and is not known here.",
        };
    }

    private async Task<string> RemoveAsync(IOpenDoor door, string name, CancellationToken cancellation)
    {
        // On a public server that would change nothing: they are let in all the same
        var key = options.Entry == EntryKind.Whitelist ? await accounts.TakeOffAsync(name, cancellation) : null;
        var here = door.Visitors.FirstOrDefault(visitor => string.Equals(visitor.Name.Value, name, StringComparison.OrdinalIgnoreCase));
        if ((key ?? here?.Key) is not { } gone)
        {
            return options.Entry == EntryKind.Whitelist ? Unknown(name) : $"{name} is not here.";
        }
        SendHome(door, gone, name);
        return options.Entry == EntryKind.Whitelist ? $"{name} is off the list." : $"{name} is being sent home, and can come back. To keep somebody away, use \"ban\".";
    }

    /// <summary>The name, then for how many days or "forever", then the reason. A name with a number of its own has to stand in quotes.</summary>
    private async Task<string> BanAsync(IOpenDoor door, IReadOnlyList<string> order, CancellationToken cancellation)
    {
        var place = order.Skip(2).TakeWhile(word => !IsLength(word)).Count() + 2;
        if (place == order.Count)
        {
            return "For how long? Such as: ban Silver Gecko 7 insults others. Or \"forever\" in place of the days.";
        }
        var name = string.Join(' ', order.Take(place).Skip(1));
        TimeSpan? length = order[place] == Forever ? null : TimeSpan.FromDays(int.Parse(order[place], CultureInfo.InvariantCulture));
        if (await accounts.BanAsync(name, length, string.Join(' ', order.Skip(place + 1)), cancellation) is not { } key)
        {
            return Unknown(name);
        }
        LogBanned(name);
        SendHome(door, key, name);
        return length is null ? $"{name} is banned for ever." : $"{name} is banned until {(clock.GetUtcNow() + length.Value).UtcDateTime:yyyy-MM-dd HH:mm} UTC.";
    }

    /// <summary>They have a moment to leave properly, which can take half a minute. Nobody has to wait for that.</summary>
    private void SendHome(IOpenDoor door, KeyFingerprint key, string name) => _ = SendHomeAsync(door, key, name);

    private async Task SendHomeAsync(IOpenDoor door, KeyFingerprint key, string name)
    {
        try
        {
            await door.RemoveAsync(key);
        }
#pragma warning disable CA1031  // Nobody waits for this one, so it has to tell itself
        catch (Exception fault)
        {
            LogNotRemoved(fault, name);
        }
#pragma warning restore CA1031
    }

    private const string Forever = "forever";

    private static bool IsLength(string word) => word == Forever || int.TryParse(word, NumberStyles.None, CultureInfo.InvariantCulture, out var days) && days is > 0 and <= 36500;

    private static string NameIn(IReadOnlyList<string> order) => string.Join(' ', order.Skip(1));

    private static string Unknown(string name) => $"Nobody is called {name} here.";

    private static string List(IEnumerable<string> lines, string none) => string.Join('\n', lines) is { Length: > 0 } text ? text : none;

    private string Describe(Player player) =>
        $"{player.Name}  ({(player.IsBanned ? "banned, " : options.Entry == EntryKind.Whitelist && !player.IsAllowed ? "not on the list, " : "")}last here {Since(player.LastSeenAt)})";

    private string Since(DateTime then) => (clock.GetUtcNow().UtcDateTime - then) switch
    {
        { TotalMinutes: < 1 } => "just now",
        { TotalHours: < 1 } time => $"{(int)time.TotalMinutes} min ago",
        { TotalDays: < 1 } time => $"{(int)time.TotalHours} h ago",
        var time => $"{(int)time.TotalDays} days ago",
    };

    [LoggerMessage(LogLevel.Information, "{Name} was put on the whitelist by the admin")]
    private partial void LogAllowed(string name);

    [LoggerMessage(LogLevel.Information, "{Name} was banned by the admin")]
    private partial void LogBanned(string name);

    [LoggerMessage(LogLevel.Error, "{Name} could not be sent home properly")]
    private partial void LogNotRemoved(Exception fault, string name);
}
