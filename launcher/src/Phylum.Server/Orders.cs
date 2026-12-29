using System.Globalization;
using System.Text.Json;
using Microsoft.Extensions.Logging;
using Phylum.Launcher.Application.Friends;
using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Domain.Friends;
using Phylum.Launcher.Domain.Servers;
using Phylum.Fleets;
using Phylum.Server.Accounts;

namespace Phylum.Server;

/// <summary>What the admin can tell the server to do, and what it answers.</summary>
internal sealed partial class Orders(OpenedDoor opened, AccountAdmin accounts, SaveVault vault, ServerIdentity identity, ServerOptions options, SettingsKeeper settings, PlayersData players, Giving giving, BackupKeeper backups, BackupWish wish, TimeProvider clock, ILogger<Orders> logger)
{
    /// <param name="order">As typed: the order first, then what it needs.</param>
    public async Task<string> DoAsync(IReadOnlyList<string> order, Giver by, CancellationToken cancellation)
    {
        if (order.Count > 0 && order[0] == DeskTalk.Settings)
        {
            if (!by.IsAdmin)
            {
                return None;  // The panel does not let it come this far. But whoever breaks into it as a moderator would find another way
            }
            return settings.Answer(order.Count > 1 ? order[1] : null);
        }
        if (order.Count > 0 && order[0] == DeskTalk.Players)
        {
            return await players.PlayersAsync(order.Count > 1 ? NameIn(order) : null, cancellation);
        }
        if (order.Count > 1 && order[0] == DeskTalk.Player)
        {
            return await players.PlayerAsync(NameIn(order), by, cancellation);
        }
        if (order.Count > 1 && order[0] == DeskTalk.Earlier)
        {
            return await players.EarlierAsync(NameIn(order), cancellation);
        }
        if (order.Count > 1 && order[0] == DeskTalk.Belongings)
        {
            return await players.BelongingsAsync(NameIn(order), cancellation);
        }
        if (order.Count > 0 && order[0] is DeskTalk.Backups or DeskTalk.BackupNow or DeskTalk.BackupRestore)
        {
            return by.IsAdmin ? await BackupAsync(order, by, cancellation) : None;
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
            ["allow", _, ..] => await AllowAsync(NameIn(order), by, cancellation),
            ["remove", _, ..] => await RemoveAsync(door, NameIn(order), by, cancellation),
            ["kick", _, ..] => await KickAsync(door, order, by, cancellation),
            ["ban", _, ..] => await BanAsync(door, order, by, cancellation),
            ["unban", _, ..] => await UnbanAsync(NameIn(order), by, cancellation),
            ["mute", _, ..] => await SplitAsync(order, IsMinutes, "For how many minutes? Such as: mute Silver Gecko, 60 insults others.", cancellation) is var said && said.Problem is { } problem ? problem
                : await MuteAsync(door, said.Name, TimeSpan.FromMinutes(int.Parse(said.Length, CultureInfo.InvariantCulture)), said.Reason, by, cancellation),
            ["unmute", _, ..] => await MuteAsync(door, NameIn(order), null, "", by, cancellation),
            ["note", _, ..] => await NoteAsync(order, by, cancellation),
            ["unlock" or "lock" or "grant" or "take" or "withdraw", ..] when !by.IsAdmin => "Only an admin can do that.",
            ["unlock", ..] => SplitAtComma(order) is (var whom, var hero) ? await giving.UnlockAsync(door, whom, string.Join(' ', hero), by, cancellation) : Giving.HelpHero,
            ["lock", ..] => SplitAtComma(order) is (var whom, var hero) ? await giving.LockAsync(door, whom, string.Join(' ', hero), by, cancellation) : Giving.HelpHero,
            ["grant", ..] => SplitAtComma(order) is (var whom, var gift) ? await giving.GrantAsync(door, whom, gift, by, cancellation) : Giving.HelpGrant,
            ["take", ..] => SplitAtComma(order) is (var whom, var loss) ? await giving.TakeAsync(door, whom, loss, by, cancellation) : Giving.HelpTake,
            ["withdraw", ..] => SplitAtComma(order) is (var whom, [var which]) ? await giving.WithdrawAsync(whom, which, cancellation) : "Which one? The panel shows the numbers. Such as: withdraw Silver Gecko, 12.",
            ["say", _, ..] => await SayAsync(door, NameIn(order)),
            ["newcode", _, ..] => await accounts.RenewRecoveryCodeAsync(NameIn(order), by, cancellation) is null ? Unknown(NameIn(order)) : $"{NameIn(order)} gets a new recovery code at the next visit. The old one no longer works.",
            ["earlier", _, ..] => await EarlierAsync(NameIn(order), cancellation),
            ["restore", _, .. , var time] when time.Contains('T', StringComparison.Ordinal) && DateTimeOffset.TryParse(time, CultureInfo.InvariantCulture, DateTimeStyles.AssumeUniversal, out var taken) => await RestoreAsync(door, NameIn([.. order.SkipLast(1)]).TrimEnd(','), all => all.Select(one => one.Taken).ToList().IndexOf(taken) + 1, by, cancellation),
            ["restore", _, .. , var number] when int.TryParse(number, NumberStyles.None, CultureInfo.InvariantCulture, out var which) => await RestoreAsync(door, NameIn([.. order.SkipLast(1)]).TrimEnd(','), _ => which, by, cancellation),
            ["restore", ..] => "Which one? \"earlier\" shows them with their numbers. Such as: restore Silver Gecko, 2.",
            _ => None,
        };
    }

    /// <returns>Always a <see cref="BackupsAnswer"/> as JSON, or why not.</returns>
    private async Task<string> BackupAsync(IReadOnlyList<string> order, Giver by, CancellationToken cancellation)
    {
        var (packs, canGoBack) = (backups.Packs(), options.Database == DatabaseKind.Sqlite);
        switch (order)
        {
            case [DeskTalk.BackupNow] when !backups.IsBusy:
                LogBackup(by.Name);
                backups.KeepSoon();
                break;
            case [DeskTalk.BackupRestore, var name]:
                if (!canGoBack || backups.IsBusy || !packs.Any(one => one.Name == name && one.Players is not null))  // Only one from the list: the name becomes a path
                {
                    return None;
                }
                LogWish(name, by.Name);
                await wish.LeaveAsync(name, cancellation);
                break;
            case [DeskTalk.BackupRestore]:
                wish.TakeBack();
                break;
        }
        return JsonSerializer.Serialize(new BackupsAnswer(backups.IsBusy, canGoBack, options.BackupEvery.TotalHours, options.BackupsKept, packs, await wish.LastAsync(cancellation)), DeskJson.Default.BackupsAnswer);
    }

    private string Address(IOpenDoor door, KeyFingerprint? key) =>
        ServerAddress.TryCreate(options.Address ?? door.Outside?.Address.ToString(), door.Port, key, out var address)
            ? address.ToString()
            : "The server does not know its own address. Write it into the settings as \"Address\".";

    private async Task<string> AllowAsync(string who, Giver by, CancellationToken cancellation)
    {
        var done = await accounts.AllowAsync(who, by, cancellation);
        if (done.Result == AllowResult.Done)
        {
            LogAllowed(done.Name, by.Name);
        }
        return done.Result switch
        {
            AllowResult.Done => $"{done.Name} can join now.",
            AllowResult.SeveralHaveThisName => $"More than one player goes by {who}. Use the number that \"waiting\" shows, such as: allow @3.",
            _ => $"{who} has not asked to join, and is not known here.",
        };
    }

    private async Task<string> RemoveAsync(IOpenDoor door, string name, Giver by, CancellationToken cancellation)
    {
        if (options.Entry != EntryKind.Whitelist)
        {
            return $"This server has no whitelist. To send somebody home: kick {name}, 0 REASON. To keep them away, use \"ban\".";
        }
        if (!by.IsAdmin)
        {
            return "Only an admin can take somebody off the whitelist, as it has no end. A moderator can kick or ban them.";
        }
        if (await accounts.TakeOffAsync(name, by, cancellation) is not { } gone)
        {
            return Unknown(name);
        }
        SendHome(door, gone, name, "");
        return $"{name} is off the list.";
    }

    private async Task<string> KickAsync(IOpenDoor door, IReadOnlyList<string> order, Giver by, CancellationToken cancellation)
    {
        var said = await SplitAsync(order, word => KickLengths.Contains(word), "After how many minutes may they come back: 0, 10 or 60? Such as: kick Silver Gecko, 10 insults others.", cancellation);
        if (said.Problem is { } problem)
        {
            return problem;
        }
        var (name, reason, length) = (said.Name, said.Reason, TimeSpan.FromMinutes(int.Parse(said.Length, CultureInfo.InvariantCulture)));
        if (reason.Length == 0 && !by.IsAdmin)
        {
            return NoReason;
        }
        if (!door.Visitors.Any(visitor => string.Equals(visitor.Name.Value, name, StringComparison.OrdinalIgnoreCase)))
        {
            return $"{name} is not here.";
        }
        if (await accounts.KickAsync(name, length, reason, by, cancellation) is not ({ } key, var until))
        {
            return Unknown(name);
        }
        LogKicked(name, by.Name);
        SendHome(door, key, name, reason);
        return until is null ? $"{name} is being sent home, and can come back at once." : $"{name} is being sent home, and can come back in {Math.Ceiling((until.Value - clock.GetUtcNow().UtcDateTime).TotalMinutes):0} minutes.";
    }

    private async Task<string> BanAsync(IOpenDoor door, IReadOnlyList<string> order, Giver by, CancellationToken cancellation)
    {
        var said = await SplitAsync(order, IsLength, "For how long? Such as: ban Silver Gecko, 7 insults others. Or \"forever\" in place of the days.", cancellation);
        if (said.Problem is { } problem)
        {
            return problem;
        }
        var (name, reason) = (said.Name, said.Reason);
        TimeSpan? length = said.Length == Forever ? null : TimeSpan.FromDays(int.Parse(said.Length, CultureInfo.InvariantCulture));
        if (!by.IsAdmin && (length is null || length > LongestOfModerators))
        {
            return $"A moderator can ban for {LongestOfModerators.TotalDays:0} days at most. An admin can do it for longer.";
        }
        if (reason.Length == 0 && !by.IsAdmin)
        {
            return NoReason;
        }
        if (await accounts.BanAsync(name, length, reason, by, cancellation) is not { } key)
        {
            return Unknown(name);
        }
        LogBanned(name, by.Name);
        SendHome(door, key, name, reason);
        return length is null ? $"{name} is banned for ever." : $"{name} is banned until {(clock.GetUtcNow() + length.Value).UtcDateTime:yyyy-MM-dd HH:mm} UTC.";
    }

    private async Task<string> UnbanAsync(string name, Giver by, CancellationToken cancellation)
    {
        // Else a moderator could take back what only an admin may give
        if (!by.IsAdmin && await accounts.IsBannedForLongerAsync(name, LongestOfModerators, cancellation))
        {
            return $"{name} was banned by an admin for longer than {LongestOfModerators.TotalDays:0} days. Only an admin can take that back.";
        }
        return await accounts.UnbanAsync(name, by, cancellation) is null ? Unknown(name) : $"{name} is no longer banned.";
    }

    private async Task<string> NoteAsync(IReadOnlyList<string> order, Giver by, CancellationToken cancellation)
    {
        if (SplitAtComma(order) is not (var name, var words))
        {
            return "Put a comma after the name, and what you want to write down behind it. Such as: note Silver Gecko, asked for help twice.";
        }
        return await accounts.NoteAsync(name, HistoryKind.Note, string.Join(' ', words), by, cancellation) is null ? Unknown(name) : $"Written down about {name}. Only admins and moderators can read it.";
    }

    /// <summary>For orders without a number that would show where the name ends: there the comma has to be.</summary>
    /// <returns>Null if there is none, or nothing behind it.</returns>
    private static (string Name, IReadOnlyList<string> Words)? SplitAtComma(IReadOnlyList<string> order)
    {
        var end = Enumerable.Range(1, order.Count - 1).FirstOrDefault(i => order[i].EndsWith(','), -1);
        return end < 0 || end == order.Count - 1 ? null : (NameBefore(order, end + 1), [.. order.Skip(end + 1)]);
    }

    /// <summary>
    /// The name, then a number (or another word) that says for how long, then the reason. A comma after the name makes it clear where that ends.
    /// </summary>
    /// <param name="help">What to say if there is no such number.</param>
    private async Task<(string? Problem, string Name, string Length, string Reason)> SplitAsync(IReadOnlyList<string> order, Func<string, bool> isLength, string help, CancellationToken cancellation)
    {
        var lengths = Enumerable.Range(2, order.Count - 2).Where(i => isLength(order[i])).ToList();
        if (lengths.Count == 0)
        {
            return (help, "", "", "");
        }
        var place = lengths.FirstOrDefault(i => order[i - 1].EndsWith(','), -1);
        if (place < 0)
        {
            place = lengths[0];
            // A name can have a number in it. "Ana 7" may be somebody who wants "Ana" to be banned in their place
            foreach (var other in lengths.Skip(1))
            {
                if (await accounts.IsKnownAsync(NameBefore(order, other), cancellation))
                {
                    return ($"Do you mean {NameBefore(order, place)} or {NameBefore(order, other)}? Put a comma after the name, such as: {order[0]} {NameBefore(order, other)}, {order[other]}", "", "", "");
                }
            }
        }
        return (null, NameBefore(order, place), order[place], string.Join(' ', order.Skip(place + 1)));
    }

    private static string NameBefore(IReadOnlyList<string> order, int end) => string.Join(' ', order.Take(end).Skip(1)).TrimEnd(',');

    /// <summary>They have a moment to leave properly, which can take half a minute. Nobody has to wait for that.</summary>
    private void SendHome(IOpenDoor door, KeyFingerprint key, string name, string why) => _ = SendHomeAsync(door, key, name, why);

    private async Task SendHomeAsync(IOpenDoor door, KeyFingerprint key, string name, string why)
    {
        try
        {
            await door.RemoveAsync(key, why.Length > 0 ? why : null);
        }
#pragma warning disable CA1031  // Nobody waits for this one, so it has to tell itself
        catch (Exception fault)
        {
            LogNotRemoved(fault, name);
        }
#pragma warning restore CA1031
    }

    private async Task<string> MuteAsync(IOpenDoor door, string name, TimeSpan? length, string reason, Giver by, CancellationToken cancellation)
    {
        if (await accounts.MuteAsync(name, length, reason, by, cancellation) is not { } key)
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
    private async Task<string> RestoreAsync(IOpenDoor door, string name, Func<IReadOnlyList<(DateTimeOffset Taken, SaveContents Contents)>, int> choose, Giver by, CancellationToken cancellation)
    {
        if (await accounts.SaveOfAsync(name, cancellation) is not { } save)
        {
            return Unknown(name);
        }
        if (door.Visitors.Any(visitor => string.Equals(visitor.Name.Value, name, StringComparison.OrdinalIgnoreCase)))
        {
            return $"{name} is here. Send them home first: kick {name}, 0";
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
        await accounts.NoteAsync(name, HistoryKind.Restored, string.Create(CultureInfo.InvariantCulture, $"What they had on {all[number - 1].Taken.UtcDateTime:yyyy-MM-dd HH:mm} UTC"), by, cancellation);
        LogRestored(name, all[number - 1].Taken, by.Name);
        return $"{name} has again what they had {Tell(all[number - 1])}. What they had until now is number 1 of \"earlier\".";
    }

    private string Tell((DateTimeOffset Taken, SaveContents Contents) one) => string.Create(CultureInfo.InvariantCulture,
        $"{Since(one.Taken.UtcDateTime)}: level {one.Contents.Level}, {one.Contents.Dna} DNA, {one.Contents.Heroes} heroes, {one.Contents.Progress.LevelsDone} levels finished");

    /// <summary>What is said to somebody who may not give this order as well.</summary>
    public const string None = "There is no such order.";

    private const string Forever = "forever", NoReason = "Write down why, behind the number. The player reads it.";

    /// <summary>In minutes.</summary>
    private static readonly string[] KickLengths = ["0", "10", "60"];

    private static readonly TimeSpan LongestOfModerators = TimeSpan.FromDays(30);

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

    [LoggerMessage(LogLevel.Information, "{Name} was put on the whitelist by {By}")]
    private partial void LogAllowed(string name, string by);

    [LoggerMessage(LogLevel.Warning, "{Name} got back the progress of {Taken}, by {By}")]
    private partial void LogRestored(string name, DateTimeOffset taken, string by);

    [LoggerMessage(LogLevel.Information, "{Name} was banned by {By}")]
    private partial void LogBanned(string name, string by);

    [LoggerMessage(LogLevel.Information, "{Name} was sent home by {By}")]
    private partial void LogKicked(string name, string by);

    [LoggerMessage(LogLevel.Information, "{By} wants a backup now")]
    private partial void LogBackup(string by);

    [LoggerMessage(LogLevel.Warning, "{By} wants the server to go back to {Name} at its next start")]
    private partial void LogWish(string name, string by);

    [LoggerMessage(LogLevel.Error, "{Name} could not be sent home properly")]
    private partial void LogNotRemoved(Exception fault, string name);
}
