using System.Collections.Concurrent;
using System.Globalization;
using System.Security.Cryptography;
using System.Xml.Linq;
using Microsoft.Extensions.Logging;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Domain.Profiles;
using Phylum.Launcher.Infrastructure;
using Phylum.Launcher.Infrastructure.Files;
using Phylum.Launcher.Infrastructure.Friends;
using Phylum.Launcher.Infrastructure.Profiles;

namespace Phylum.Fleets;

/// <summary>How much the pictures of all heroes may take on the door's disk.</summary>
internal sealed record PictureRoom(long Bytes);

/// <summary>
/// The door's side of all progress. Every save belongs here, and a fleet has a copy of a player's for as long as they play there. What it brings
/// back is looked at before it takes the old one's place: a fleet runs the game server, and that may have been broken into.
/// </summary>
internal sealed partial class SaveVault(LauncherFolders folders, ISaveStore saves, PictureRoom room, TimeProvider clock, ILogger<SaveVault> logger, IWaitingChanges? changes = null) : IDisposable
{
    /// <summary>In the door's data folder: as they were before a visit, and what was refused last.</summary>
    internal const string Earlier = "before-playing", Refused = "refused-saves";

    /// <summary>The last ten are kept. Somebody who comes and goes all the time must not push out the ones that matter.</summary>
    private static readonly TimeSpan BetweenEarlier = TimeSpan.FromHours(1);

    /// <summary>What was taken by mistake cannot always be given back as it was. But a whole list of items must not push out all the others either.</summary>
    private static readonly TimeSpan BetweenTaking = TimeSpan.FromMinutes(5);

    private readonly ConcurrentDictionary<SaveKey, Loan> _loans = [];

    /// <summary>The changes for which was kept what the player had before.</summary>
    private readonly ConcurrentDictionary<string, bool> _kept = [];
    private readonly ConcurrentDictionary<SaveKey, Gate> _gates = [];
    private readonly SaveCheck _check = new(clock);
    private readonly LookLedger _looks = new(folders, saves, room.Bytes);
    private readonly SemaphoreSlim _numbering = new(1);
    private HashSet<string>? _numbers;

    /// <summary>A save has taken the old one's place, with what is in it. Called from any thread.</summary>
    public event Action<SaveKey, SaveNumbers>? Stored;

    public void Dispose()
    {
        _numbering.Dispose();
        _looks.Dispose();
    }

    /// <summary>Gives the fleet the player's save, unless it has it already. One that has it from an earlier stay brings it back first.</summary>
    /// <exception cref="IOException">It cannot be. Then they must not play there: they would begin anew, or in two places at once.</exception>
    public async Task LendAsync(Player player, FleetSession to)
    {
        using var alone = await AloneAsync(player.Save, CancellationToken.None);
        if (_loans.TryGetValue(player.Save, out var other))
        {
            if (other.Fleet == to)
            {
                return;
            }
            if (!await other.Fleet.ReleaseAsync(player.Save, CancellationToken.None) && !other.Fleet.Ended.IsCompleted)
            {
                throw new IOException($"The fleet \"{other.Fleet.Name}\" does not let go of {player.Name}.");
            }
            _loans.TryRemove(new KeyValuePair<SaveKey, Loan>(player.Save, other));
        }
        var loan = _loans[player.Save] = new Loan(to, player);
        try
        {
            var save = await saves.ReadAsync(player.Save, CancellationToken.None);
            if (save?.Length > FleetWire.LargestSave)
            {
                throw new InvalidDataException($"It has {save.Length} bytes.");  // The fleet would hang up, on everybody who is there
            }
            if (save is not null)
            {
                await KeepEarlierAsync(player.Save, save, BetweenEarlier);
                foreach (var look in await saves.ReadLooksAsync(save, CancellationToken.None))
                {
                    to.Give(player.Save, look);
                }
            }
            to.Give(player.Save, save);
        }
        catch (Exception fault)
        {
            _loans.TryRemove(new KeyValuePair<SaveKey, Loan>(player.Save, loan));
            throw new IOException($"The save of {player.Name} could not be handed over.", fault);  // A damaged one as well. Without it they would begin anew
        }
    }

    /// <summary>What a fleet brings back takes the old one's place, if it can be true.</summary>
    /// <param name="looks">Of heroes that were changed there.</param>
    /// <exception cref="IOException">It could not be stored, such as on a full disk. Then it has to be tried again: nobody else has it.</exception>
    public async Task TakeBackAsync(SaveKey save, FleetSession from, byte[] content, IReadOnlyList<HeroLook> looks)
    {
        if (!_loans.TryGetValue(save, out var loan) || loan.Fleet != from)
        {
            if (from.Quota.TryTake())
            {
                LogNotTheirs(from.Name, save.Value);
            }
            return;
        }
        var name = loan.Player.Name.Value;
        if (ServerSave.Read(content) is not { } user)
        {
            if (from.Quota.TryTake())
            {
                LogNoSave(from.Name, name);
            }
            return;
        }
        var before = await ReadAsync(save);
        var (absurd, odd, take) = _check.Look(save, user, before, from.Rules.Game);
        var size = ServerSave.WithoutPassword(user).Length;
        if (size > FleetWire.LargestSave)  // Written out it can be much larger than it came
        {
            absurd ??= string.Create(CultureInfo.InvariantCulture, $"a save of {size} bytes");
        }
        if (absurd is not null)
        {
            if (!loan.IsRefused)
            {
                LogRefused(from.Name, name, absurd, Refused);
            }
            loan.IsRefused = true;
            if (size > FleetWire.LargestSave)
            {
                return;
            }
            // In case it was right after all, and the limit is wrong
            await SafeFile.WriteAsync(Path.Combine(folders.Data, Refused, save.Value + ".xml"), ServerSave.WithoutPassword(user), CancellationToken.None);
            return;
        }
        if (odd is not null && !loan.IsOdd)
        {
            loan.IsOdd = true;
            LogOdd(from.Name, name, odd);
        }
        user.SetElementValue("name", name);
        user.Element("account")!.SetElementValue("id", before is not null && NumberIn(before) is { Length: > 0 } number ? number : await NewNumberAsync(NumberIn(user)));
        await StoreAsync(save, user, before, looks, name, from.Quota);
        take();
    }

    private async Task StoreAsync(SaveKey save, XElement user, XElement? before, IReadOnlyList<HeroLook> looks, string name, Quota? quota = null)
    {
        await _looks.LoadAsync();
        var (wanted, isStored) = (LooksOf(user), false);
        _looks.Use(wanted);
        try
        {
            await TakeLooksAsync(user, looks, name, quota);
            await saves.WriteAsync(save, ServerSave.WithoutPassword(user), CancellationToken.None);
            isStored = true;
        }
        finally
        {
            _looks.Leave(null, isStored ? wanted.Except(LooksOf(user)) : wanted);
        }
        _looks.Leave(save, before is null ? [] : LooksOf(before));
        Stored?.Invoke(save, SaveNumbers.Of(user));
        await SettleStoredAsync(save, user);
    }

    private static List<HeroLookId> LooksOf(XElement user) => [.. ServerSave.ChangedHeroes(user).Select(hero => new HeroLookId(hero.Id, hero.Version)).Distinct()];

    /// <summary>Whether any fleet has it.</summary>
    public bool IsLent(SaveKey save) => _loans.ContainsKey(save);

    public bool IsLent(SaveKey save, FleetSession to) => _loans.TryGetValue(save, out var loan) && loan.Fleet == to;

    /// <summary>
    /// Has the player's fleet do what the host wants to be done. Does nothing if they are in none: it is done before their next sign-in. It can be stopped
    /// at any time, as each change has a number: one that was done all the same is not done again.
    /// </summary>
    public async Task CarryOutAsync(SaveKey save, CancellationToken cancellation)
    {
        if (changes is null || !_loans.ContainsKey(save))
        {
            return;
        }
        try
        {
            using var alone = await AloneAsync(save, cancellation);
            foreach (var change in await changes.OfAsync(save, cancellation))
            {
                // Somebody may have withdrawn it while the one before was done
                if (!_loans.TryGetValue(save, out var loan) || !await changes.IsWaitingAsync(change.Number, cancellation) || !await TryAsync(save, loan.Fleet, change, cancellation))
                {
                    return;  // A fleet that does not answer once is not asked for all the others: that could take minutes
                }
            }
        }
        catch (OperationCanceledException) when (cancellation.IsCancellationRequested)
        {
            // The rest waits
        }
#pragma warning disable CA1031  // Such as a database that is away. It waits, is tried again, and must not keep anybody from playing
        catch (Exception fault)
        {
            LogNotCarriedOut(fault, save.Value);
        }
#pragma warning restore CA1031
    }

    /// <returns>False if the fleet did not answer.</returns>
    private async Task<bool> TryAsync(SaveKey save, FleetSession fleet, AccountChange change, CancellationToken cancellation)
    {
        // Once for each change. One that waits for the end of a level is tried again and again
        if (!_kept.ContainsKey(change.Number) && await ReadAsync(save) is { } before && !ServerSave.HasChange(before, change.Number))
        {
            var isTaken = change.Kind is ChangeKind.TakeHero or ChangeKind.TakeItem;
            await KeepEarlierAsync(save, ServerSave.WithoutPassword(before), isTaken ? BetweenTaking : BetweenEarlier);
            _kept[change.Number] = true;
        }
        var answer = await fleet.ChangeAsync(save, change, cancellation);
        // What a fleet says is not enough: only what is on our disk is done. It may have been refused there
        if (answer is null || answer == ChangeAnswer.Done && !(await ReadAsync(save) is { } after && ServerSave.HasChange(after, change.Number)))
        {
            return false;
        }
        if (answer != ChangeAnswer.Later)
        {
            await changes!.SettleAsync(save, change.Number, answer.Value, CancellationToken.None);
            _kept.TryRemove(change.Number, out _);
        }
        return true;
    }

    /// <summary>A save can have a change in it that nobody waits for any more: the answer was lost, or somebody withdrew it at the last moment.</summary>
    private async Task SettleStoredAsync(SaveKey save, XElement user)
    {
        if (changes is null || ServerSave.Changes(user).ToList() is not { Count: > 0 } numbers)
        {
            return;
        }
        try
        {
            await changes.SettleAllAsync(save, numbers, CancellationToken.None);
        }
#pragma warning disable CA1031  // Such as a database that is away. The progress is stored, and that must not count as failed
        catch (Exception fault)
        {
            LogNotCarriedOut(fault, save.Value);
        }
#pragma warning restore CA1031
    }

    /// <returns>What somebody owns, as it was last stored. Null if they have no save.</returns>
    public async Task<SaveBelongings?> BelongingsAsync(SaveKey save) => await ReadAsync(save) is { } user ? SaveBelongings.Of(user) : null;

    /// <summary>The fleet has let go of the player, and has brought everything back.</summary>
    /// <returns>Whether it had them.</returns>
    public bool End(SaveKey save, FleetSession from) => _loans.TryGetValue(save, out var loan) && loan.Fleet == from && _loans.TryRemove(new KeyValuePair<SaveKey, Loan>(save, loan));

    /// <summary>The fleet is gone.</summary>
    public void EndAll(FleetSession from)
    {
        foreach (var (save, loan) in _loans.Where(one => one.Value.Fleet == from))
        {
            _loans.TryRemove(new KeyValuePair<SaveKey, Loan>(save, loan));
        }
    }

    /// <summary>What there is to go back to, the newest first.</summary>
    public async Task<IReadOnlyList<(DateTimeOffset Taken, SaveContents Contents)>> EarlierAsync(SaveKey save, CancellationToken cancellation)
    {
        var found = new List<(DateTimeOffset, SaveContents)>();
        foreach (var (taken, path) in Backups.Kept(folders, Earlier, save).Reverse())
        {
            if (ServerSave.Read(await SafeFile.ReadAsync(path, cancellation)) is { } user)
            {
                found.Add((taken, ServerSave.Contents(user)));
            }
        }
        return found;
    }

    /// <summary>Puts the player back to how they were then. What they have now is kept first.</summary>
    /// <returns>False if they are playing, or there is no such save.</returns>
    public async Task<bool> RestoreAsync(SaveKey save, DateTimeOffset taken, CancellationToken cancellation)
    {
        using var alone = await AloneAsync(save, cancellation);  // Else they could come in at this moment with the old one
        // Their line may have broken, and the fleet still has them
        if (_loans.TryGetValue(save, out var loan) && !await loan.Fleet.ReleaseAsync(save, cancellation) || Backups.Kept(folders, Earlier, save).FirstOrDefault(one => one.Taken == taken).Path is not { } path
            || ServerSave.Read(await SafeFile.ReadAsync(path, cancellation)) is not { } user)
        {
            return false;
        }
        var now = await ReadAsync(save);
        if (now is not null)
        {
            await Backups.KeepAsync(folders, Earlier, save, ServerSave.WithoutPassword(now), cancellation);
        }
        await StoreAsync(save, user, now, [], save.Value);  // The pictures of then may be gone, and those heroes get their original look
        return true;
    }

    private async Task KeepEarlierAsync(SaveKey save, byte[] content, TimeSpan between)
    {
        var last = Backups.Kept(folders, Earlier, save).Select(one => one.Taken).LastOrDefault();
        if (last > clock.GetUtcNow() - between && last <= clock.GetUtcNow())
        {
            return;
        }
        try
        {
            await Backups.KeepAsync(folders, Earlier, save, content, CancellationToken.None);
        }
        catch (Exception fault) when (fault is IOException or UnauthorizedAccessException)
        {
            LogNotKept(fault, save.Value);  // No reason to keep anybody from playing
        }
    }

    /// <summary>
    /// Only those that a hero in the save has and that are not here yet. So a fleet can neither fill the disk with others nor put its own in the
    /// place of another player's. A hero whose pictures are nowhere gets its original look: the game would not get past the login.
    /// </summary>
    private async Task TakeLooksAsync(XElement user, IReadOnlyList<HeroLook> looks, string name, Quota? quota)
    {
        foreach (var (hero, id, version) in ServerSave.ChangedHeroes(user).ToList())
        {
            var look = new HeroLookId(id, version);
            if (saves.HasLook(look))
            {
                continue;
            }
            var brought = looks.FirstOrDefault(one => one.Id == look);
            if (brought is not null && !_looks.TryAdd(brought))
            {
                if (quota?.TryTake() != false)
                {
                    LogNoRoom(name, folders.HeroPictures);
                }
                brought = null;
            }
            if (brought is not null)
            {
                await saves.KeepLookAsync(brought, CancellationToken.None);
            }
            else
            {
                ServerSave.SetLook(hero, null);
            }
        }
    }

    /// <summary>The game server gives a new player one by chance. Two players on one server must never have the same.</summary>
    private async Task<string> NewNumberAsync(string wanted)
    {
        await _numbering.WaitAsync();
        try
        {
            if (_numbers is null)
            {
                var numbers = new HashSet<string>();
                foreach (var path in Directory.Exists(folders.Saves) ? Directory.EnumerateFiles(folders.Saves, "*.xml") : [])
                {
                    if (ServerSave.Read(await SafeFile.ReadAsync(path, CancellationToken.None)) is { } user)
                    {
                        numbers.Add(NumberIn(user));
                    }
                }
                _numbers = numbers;
            }
            while (!int.TryParse(wanted, NumberStyles.None, CultureInfo.InvariantCulture, out var number) || number == 0 || !_numbers.Add(wanted))
            {
                wanted = RandomNumberGenerator.GetInt32(1, int.MaxValue).ToString(CultureInfo.InvariantCulture);
            }
            return wanted;
        }
        finally
        {
            _numbering.Release();
        }
    }

    private static string NumberIn(XElement user) => user.Element("account")?.Element("id")?.Value ?? "";

    /// <summary>Null as well if ours is damaged: what comes back can only be better.</summary>
    private async Task<XElement?> ReadAsync(SaveKey save)
    {
        try
        {
            return await saves.ReadAsync(save, CancellationToken.None) is { } content ? ServerSave.Read(content) : null;
        }
        catch (InvalidDataException)
        {
            return null;
        }
    }

    /// <summary>Nobody else lends or restores this save until the end of it.</summary>
    private async Task<IDisposable> AloneAsync(SaveKey save, CancellationToken cancellation)
    {
        var gate = _gates.GetOrAdd(save, _ => new Gate());
        await gate.WaitAsync(cancellation);
        return gate;
    }

    private sealed class Gate : IDisposable
    {
        private readonly SemaphoreSlim _free = new(1);

        public Task WaitAsync(CancellationToken cancellation) => _free.WaitAsync(cancellation);

        public void Dispose() => _free.Release();
    }

    private sealed class Loan(FleetSession fleet, Player player)
    {
        public FleetSession Fleet => fleet;

        public Player Player => player;

        public bool IsRefused { get; set; }

        public bool IsOdd { get; set; }
    }

    [LoggerMessage(LogLevel.Warning, "What the host gives to or takes from {Save} has to wait. It is tried again")]
    private partial void LogNotCarriedOut(Exception fault, string save);

    [LoggerMessage(LogLevel.Error, "The fleet \"{Fleet}\" sent progress of {Save}, who does not play there. It is not taken")]
    private partial void LogNotTheirs(string fleet, string save);

    [LoggerMessage(LogLevel.Error, "The fleet \"{Fleet}\" sent something that is no save for {Name}. The old one stays")]
    private partial void LogNoSave(string fleet, string name);

    [LoggerMessage(LogLevel.Error, "The fleet \"{Fleet}\" says what cannot be of {Name}: {What}. The old save stays, and what was sent is in the folder {Folder}")]
    private partial void LogRefused(string fleet, string name, string what, string folder);

    [LoggerMessage(LogLevel.Warning, "In the fleet \"{Fleet}\", {Name} won a lot at once: {What}. It is taken")]
    private partial void LogOdd(string fleet, string name, string what);

    [LoggerMessage(LogLevel.Error, "There is no room for more pictures of heroes, so one of {Name} gets its original look. \"PicturesMegabytes\" in the settings allows more in {Folder}")]
    private partial void LogNoRoom(string name, string folder);

    [LoggerMessage(LogLevel.Warning, "No copy of the save {Save} could be kept from before this visit")]
    private partial void LogNotKept(Exception fault, string save);
}
