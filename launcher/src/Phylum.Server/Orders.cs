using System.Globalization;
using Microsoft.Extensions.Logging;
using Phylum.Launcher.Application.Friends;
using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Domain.Friends;
using Phylum.Launcher.Domain.Servers;
using Phylum.Fleets;
using Phylum.Server.Accounts;

namespace Phylum.Server;

/// <summary>What the admin can tell the server to do, and what it answers.</summary>
internal sealed partial class Orders(OpenedDoor opened, AccountAdmin accounts, SaveVault vault, ServerIdentity identity, ServerOptions options, SettingsKeeper settings, PlayersData players, TimeProvider clock, ILogger<Orders> logger)
{
    /// <param name="order">As typed: the order first, then what it needs.</param>
    public async Task<string> DoAsync(IReadOnlyList<string> order, CancellationToken cancellation)
    {
        if (order.Count > 0 && order[0] == DeskTalk.Settings)
        {
            return settings.Answer(order.Count > 1 ? order[1] : null);
        }
        if (order.Count > 0 && order[0] == DeskTalk.Players)
        {
            return await players.PlayersAsync(order.Count > 1 ? NameIn(order) : null, cancellation);
        }
        if (order.Count > 1 && order[0] == DeskTalk.Earlier)
        {
            return await players.EarlierAsync(NameIn(order), cancellation);
        }
        if (opened.Now is not { } door)
        {
            return "The server is not open yet. Try again in a moment.";
        }
        return order switch
        {
            ["address"] => Address(door, key: null),
            ["address", "full"] => Address(door, KeyFingerprint.Of((await identity.GetAsync(cancellation)).Key.PublicKey.Span)),
            ["invite"] => (await door.InviteAsync(cancellation)).ToCode(),
            ["who"] => List(door.Visitors.Select(visitor => visitor.Name.Value).Order(StringComparer.OrdinalIgnoreCase), "Nobody is here."),
            ["fleets"] => List(door.Fleets.Select(fleet => $"{(fleet.Name.Length > 0 ? fleet.Name : options.Name)}  {fleet.Players.Count} of {fleet.Places}{(fleet.Players.Count > 0 ? ": " : "")}{string.Join(", ", fleet.Players)}"),
                "No game server is running right now."),
            ["waiting"] => List((await accounts.WaitingAsync(cancellation)).Select(one =>
                $"{AccountAdmin.NumberSign}{one.Number}  {one.Name}  ({Since(one.AskedAt)}, key {one.KeyStart}{(one.IsKnown ? ", has an account here" : "")})"), "Nobody waits."),
            ["players"] => List((await accounts.PlayersAsync(cancellation)).Select(Describe), "Nobody has played here yet."),
            ["allow", _, ..] => await AllowAsync(NameIn(order), cancellation),
            ["remove", _, ..] => await RemoveAsync(door, NameIn(order), cancellation),
            ["ban", _, ..] => await BanAsync(door, order, cancellation),
            ["unban", _, ..] => await accounts.UnbanAsync(NameIn(order), cancellation) is null ? Unknown(NameIn(order)) : $"{NameIn(order)} is no longer banned.",
            ["mute", _, .. , var minutes] when IsMinutes(minutes) => await MuteAsync(door, NameIn([.. order.SkipLast(1)]).TrimEnd(','), TimeSpan.FromMinutes(int.Parse(minutes, CultureInfo.InvariantCulture)), cancellation),
            ["mute", ..] => "For how many minutes? Such as: mute Silver Gecko, 60.",
            ["unmute", _, ..] => await MuteAsync(door, NameIn(order), null, cancellation),
            ["say", _, ..] => await SayAsync(door, NameIn(order)),
            ["newcode", _, ..] => await accounts.RenewRecoveryCodeAsync(NameIn(order), cancellation) is null ? Unknown(NameIn(order)) : $"{NameIn(order)} gets a new recovery code at the next visit. The old one no longer works.",
            ["earlier", _, ..] => await EarlierAsync(NameIn(order), cancellation),
            ["restore", _, .. , var time] when time.Contains('T', StringComparison.Ordinal) && DateTimeOffset.TryParse(time, CultureInfo.InvariantCulture, DateTimeStyles.AssumeUniversal, out var taken) => await RestoreAsync(door, NameIn([.. order.SkipLast(1)]).TrimEnd(','), all => all.Select(one => one.Taken).ToList().IndexOf(taken) + 1, cancellation),
            ["restore", _, .. , var number] when int.TryParse(number, NumberStyles.None, CultureInfo.InvariantCulture, out var which) => await RestoreAsync(door, NameIn([.. order.SkipLast(1)]).TrimEnd(','), _ => which, cancellation),
            ["restore", ..] => "Which one? \"earlier\" shows them with their numbers. Such as: restore Silver Gecko, 2.",
            _ => "There is no such order.",
        };
    }

    private string Address(IOpenDoor door, KeyFingerprint? key) =>
        ServerAddress.TryCreate(options.Address ?? door.Outside?.Address.ToString(), door.Port, key, out var address)
            ? address.ToString()
            : "The server does not know its own address. Write it into the settings as \"Address\".";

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
            AllowResult.SeveralHaveThisName => $"More than one player goes by {who}. Use the number that \"waiting\" shows, such as: allow @3.",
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
        return key is not null ? $"{name} is off the list." : $"{name} is being sent home, and can come back. To keep somebody away, use \"ban\".";
    }

    /// <summary>The name, then for how many days or "forever", then the reason. A comma after the name makes it clear where that ends.</summary>
    private async Task<string> BanAsync(IOpenDoor door, IReadOnlyList<string> order, CancellationToken cancellation)
    {
        var lengths = Enumerable.Range(2, order.Count - 2).Where(i => IsLength(order[i])).ToList();
        if (lengths.Count == 0)
        {
            return "For how long? Such as: ban Silver Gecko, 7 insults others. Or \"forever\" in place of the days.";
        }
        var place = lengths.FirstOrDefault(i => order[i - 1].EndsWith(','), -1);
        if (place < 0)
        {
            place = lengths[0];
            // A name can have a number in it. "Ana 7" may be somebody who wants "Ana" to be banned in their place
            foreach (var other in lengths.Skip(1))
            {
                if (await accounts.IsKnownAsync(NameBefore(other), cancellation))
                {
                    return $"Do you mean {NameBefore(place)} or {NameBefore(other)}? Put a comma after the name, such as: ban {NameBefore(other)}, {order[other]}";
                }
            }
        }
        var name = NameBefore(place);
        TimeSpan? length = order[place] == Forever ? null : TimeSpan.FromDays(int.Parse(order[place], CultureInfo.InvariantCulture));
        if (await accounts.BanAsync(name, length, string.Join(' ', order.Skip(place + 1)), cancellation) is not { } key)
        {
            return Unknown(name);
        }
        LogBanned(name);
        SendHome(door, key, name);
        return length is null ? $"{name} is banned for ever." : $"{name} is banned until {(clock.GetUtcNow() + length.Value).UtcDateTime:yyyy-MM-dd HH:mm} UTC.";

        string NameBefore(int end) => string.Join(' ', order.Take(end).Skip(1)).TrimEnd(',');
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

    private async Task<string> MuteAsync(IOpenDoor door, string name, TimeSpan? length, CancellationToken cancellation)
    {
        if (await accounts.MuteAsync(name, length, cancellation) is not { } key)
        {
            return Unknown(name);
        }
        await door.MuteAsync(key, length);
        return length is { } time ? $"{name} writes nothing in the chat for {time.TotalMinutes:0} minutes." : $"{name} may write again.";
    }

    private static async Task<string> SayAsync(IOpenDoor door, string text)
    {
        return await door.SayAsync(text) is { Count: > 0 } missed ? $"Not everybody can read it: {string.Join(", ", missed)} did not answer." : "Everybody who is here can read it in the chat.";
    }

    private async Task<string> EarlierAsync(string name, CancellationToken cancellation) => await accounts.SaveOfAsync(name, cancellation) is { } save
        ? List((await vault.EarlierAsync(save, cancellation)).Select((one, i) => $"{i + 1}  {Tell(one)}"), $"There is nothing of {name} from before.") : Unknown(name);

    /// <param name="choose">Which of them, beginning with 1. The panel names the time: a number means another one as soon as something new is kept.</param>
    private async Task<string> RestoreAsync(IOpenDoor door, string name, Func<IReadOnlyList<(DateTimeOffset Taken, SaveContents Contents)>, int> choose, CancellationToken cancellation)
    {
        if (await accounts.SaveOfAsync(name, cancellation) is not { } save)
        {
            return Unknown(name);
        }
        if (door.Visitors.Any(visitor => string.Equals(visitor.Name.Value, name, StringComparison.OrdinalIgnoreCase)))
        {
            return $"{name} is here. Send them home first: remove {name}";
        }
        var all = await vault.EarlierAsync(save, cancellation);
        var number = choose(all);
        if (number < 1 || number > all.Count)
        {
            return $"There is no {(number < 1 ? "such save any more" : $"number {number}")}. \"earlier {name}\" shows them.";
        }
        if (!await vault.RestoreAsync(save, all[number - 1].Taken, cancellation))
        {
            return "That did not work. Try again in a moment.";
        }
        LogRestored(name, all[number - 1].Taken);
        return $"{name} has again what they had {Tell(all[number - 1])}. What they had until now is number 1 of \"earlier\".";
    }

    private string Tell((DateTimeOffset Taken, SaveContents Contents) one) => string.Create(CultureInfo.InvariantCulture,
        $"{Since(one.Taken.UtcDateTime)}: level {one.Contents.Level}, {one.Contents.Dna} DNA, {one.Contents.Heroes} heroes, {one.Contents.Progress.LevelsDone} levels finished");

    private const string Forever = "forever";

    private static bool IsLength(string word) => word == Forever || int.TryParse(word, NumberStyles.None, CultureInfo.InvariantCulture, out var days) && days is > 0 and <= 36500;

    private static bool IsMinutes(string word) => int.TryParse(word, NumberStyles.None, CultureInfo.InvariantCulture, out var minutes) && minutes is > 0 and <= 60 * 24 * 365;

    private static string NameIn(IReadOnlyList<string> order) => string.Join(' ', order.Skip(1));

    private static string Unknown(string name) => $"Nobody is called {name} here.";

    private static string List(IEnumerable<string> lines, string none) => string.Join('\n', lines) is { Length: > 0 } text ? text : none;

    private string Describe(Player player) =>
        $"{player.Name}  ({(player.Ban is not null ? "banned, " : options.Entry == EntryKind.Whitelist && !player.IsAllowed ? "not on the list, " : "")}last here {Since(player.LastSeenAt)})";

    private string Since(DateTime then) => (clock.GetUtcNow().UtcDateTime - then) switch
    {
        { TotalMinutes: < 1 } => "just now",
        { TotalHours: < 1 } time => $"{(int)time.TotalMinutes} min ago",
        { TotalDays: < 1 } time => $"{(int)time.TotalHours} h ago",
        var time => $"{(int)time.TotalDays} days ago",
    };

    [LoggerMessage(LogLevel.Information, "{Name} was put on the whitelist by the admin")]
    private partial void LogAllowed(string name);

    [LoggerMessage(LogLevel.Warning, "{Name} got back the progress of {Taken}, by the admin")]
    private partial void LogRestored(string name, DateTimeOffset taken);

    [LoggerMessage(LogLevel.Information, "{Name} was banned by the admin")]
    private partial void LogBanned(string name);

    [LoggerMessage(LogLevel.Error, "{Name} could not be sent home properly")]
    private partial void LogNotRemoved(Exception fault, string name);
}
