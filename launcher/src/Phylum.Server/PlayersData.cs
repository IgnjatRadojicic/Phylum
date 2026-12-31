using System.Text.Json;
using Phylum.Fleets;
using Phylum.Launcher.Application.Friends;
using Phylum.Launcher.Domain.Profiles;
using Phylum.Server.Accounts;

namespace Phylum.Server;

/// <summary>What the orders "players", "waiting" and "earlier" say, but for the panel's pages in place of a person.</summary>
internal sealed class PlayersData(OpenedDoor opened, AccountAdmin accounts, PlayerBook book, ChangeBook changes, SaveVault vault, ServerOptions options)
{
    /// <summary>Who is here and in which fleet, by the name in capitals.</summary>
    private Dictionary<string, string> Here => (opened.Now?.Fleets ?? []).SelectMany(fleet => fleet.Players.Select(player => (Key: player.ToUpperInvariant(), fleet.Name))).DistinctBy(one => one.Key).ToDictionary(one => one.Key, one => one.Name);

    /// <param name="question">A <see cref="PlayersQuestion"/> as JSON.</param>
    /// <returns>A <see cref="PlayersAnswer"/> as JSON.</returns>
    public async Task<string> PlayersAsync(string? question, CancellationToken cancellation)
    {
        var asked = question is null ? null : JsonSerializer.Deserialize(question, DeskJson.Default.PlayersQuestion);
        var waiting = (await accounts.WaitingAsync(cancellation)).Select(one => new WaitingView(one.Number, one.Name, one.AskedAt, one.KeyStart, one.IsKnown)).ToList();
        var (counts, found, players) = await book.FindAsync(asked ?? PlayersQuestion.Usual, Here, waiting.Count, cancellation);
        return JsonSerializer.Serialize(new PlayersAnswer(options.Entry == EntryKind.Whitelist, counts, found, players, waiting), DeskJson.Default.PlayersAnswer);
    }

    /// <returns>A <see cref="PlayerPage"/> as JSON, or "null" if nobody has this name here.</returns>
    public async Task<string> PlayerAsync(string name, Giver by, CancellationToken cancellation) =>
        await book.ReadAsync(name, Here, by.IsAdmin, cancellation) is { } page ? JsonSerializer.Serialize(page, DeskJson.Default.PlayerPage) : "null";

    /// <returns>A <see cref="BelongingsAnswer"/> as JSON.</returns>
    public async Task<string> BelongingsAsync(string name, CancellationToken cancellation)
    {
        var owned = await accounts.SaveOfAsync(name, cancellation) is { } save ? await vault.BelongingsAsync(save) : null;
        return JsonSerializer.Serialize(new BelongingsAnswer(owned is null ? null : [.. owned.Heroes.Select(hero => new HeroView(hero.Name, hero.IsInSquad))], owned?.Picks ?? 0, owned?.Room ?? 0,
            [.. (owned?.Items ?? []).Select(item => new ItemView(item.Number, item.Part, item.Suffix, item.Level, item.Rarity, item.WornBy))], await changes.LastAsync(name, cancellation)), DeskJson.Default.BelongingsAnswer);
    }

    /// <returns>A list of <see cref="EarlierView"/> as JSON.</returns>
    public async Task<string> EarlierAsync(string name, CancellationToken cancellation)
    {
        IReadOnlyList<EarlierView> earlier = await accounts.SaveOfAsync(name, cancellation) is not { } save ? [] : [.. (await vault.EarlierAsync(save, cancellation))
            .Select((one, i) => new EarlierView(i + 1, one.Taken.UtcDateTime, one.Contents.Level, one.Contents.Dna, one.Contents.Heroes, one.Contents.Progress.LevelsDone))];
        return JsonSerializer.Serialize(earlier, DeskJson.Default.IReadOnlyListEarlierView);
    }
}
