using Phylum.Launcher.Application.Playing;

namespace Phylum.Fleets;

/// <summary>What the game servers allow: the same in all fleets, but for what the host has chosen for one of them.</summary>
/// <param name="own">By the fleet's place, beginning with 0.</param>
internal sealed class FleetRules(ServerRules all, IReadOnlyDictionary<int, IReadOnlyDictionary<string, string>>? own = null)
{
    public ServerRules this[int place] => own?.GetValueOrDefault(place) is { } theirs ? all with { Game = GameRules.Join(all.Game, theirs) } : all;
}
