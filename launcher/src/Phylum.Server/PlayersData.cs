using System.Text.Json;
using Phylum.Fleets;
using Phylum.Launcher.Application.Friends;
using Phylum.Launcher.Domain.Profiles;
using Phylum.Server.Accounts;

namespace Phylum.Server;

/// <summary>What the orders "players", "waiting" and "earlier" say, but for the panel's pages in place of a person.</summary>
internal sealed class PlayersData(OpenedDoor opened, AccountAdmin accounts, SaveVault vault, ServerOptions options)
{
    /// <returns>A <see cref="PlayersAnswer"/> as JSON.</returns>
    public async Task<string> PlayersAsync(string? search, CancellationToken cancellation)
    {
        var here = (opened.Now?.Fleets ?? []).SelectMany(fleet => fleet.Players.Select(player => (player, Fleet: fleet.Name))).DistinctBy(one => one.player, StringComparer.OrdinalIgnoreCase)
            .ToDictionary(one => one.player, one => one.Fleet, StringComparer.OrdinalIgnoreCase);
        var players = (await accounts.PlayersAsync(cancellation, search, here.Keys)).Select(one =>
            new PlayerView(one.Name, here.GetValueOrDefault(one.Name), one.IsAllowed, one.LastSeenAt, one.Ban is not null, one.Ban?.Until, one.Ban?.Reason, one.MutedUntil));
        var waiting = (await accounts.WaitingAsync(cancellation)).Select(one => new WaitingView(one.Number, one.Name, one.AskedAt, one.KeyStart, one.IsKnown));
        return JsonSerializer.Serialize(new PlayersAnswer(options.Entry == EntryKind.Whitelist, await accounts.CountPlayersAsync(cancellation), here.Count, [.. players], [.. waiting]), DeskJson.Default.PlayersAnswer);
    }

    /// <returns>A list of <see cref="EarlierView"/> as JSON.</returns>
    public async Task<string> EarlierAsync(string name, CancellationToken cancellation)
    {
        IReadOnlyList<EarlierView> earlier = await accounts.SaveOfAsync(name, cancellation) is not { } save ? [] : [.. (await vault.EarlierAsync(save, cancellation))
            .Select((one, i) => new EarlierView(i + 1, one.Taken.UtcDateTime, one.Contents.Level, one.Contents.Dna, one.Contents.Heroes, one.Contents.Progress.LevelsDone))];
        return JsonSerializer.Serialize(earlier, DeskJson.Default.IReadOnlyListEarlierView);
    }
}
