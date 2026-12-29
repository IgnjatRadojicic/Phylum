using System.Security.Claims;
using Phylum.Panel.Server;
using Phylum.Server;

namespace Phylum.Panel.Api;

/// <summary>Who plays here. What is done about somebody goes as a command, so that all of it is in the diary in the same words.</summary>
internal static class PlayersApi
{
    private const int LongestSearch = 64;

    private static IResult Off => Results.Json(new Trouble("The players can only be seen while the server is on"), statusCode: StatusCodes.Status503ServiceUnavailable);

    public static void MapPlayers(this WebApplication app)
    {
        var players = app.MapGroup("/api/players");
        players.MapGet("", async (string? search, PlayerFilter? filter, PlayerSort? sort, bool? descending, int? page, ClaimsPrincipal who, DoorLine door, CancellationToken cancellation) =>
        {
            var usual = PlayersQuestion.Usual;
            var question = new PlayersQuestion(search is { Length: > LongestSearch } ? search[..LongestSearch] : search, filter ?? usual.Filter, sort ?? usual.Sort, descending ?? usual.IsDescending, page ?? usual.Page);
            return await door.PlayersAsync(question, PanelApp.GiverOf(who), cancellation) is { } answer ? Results.Ok(answer) : Off;
        });
        players.MapGet("/{name}", async (string name, ClaimsPrincipal who, DoorLine door, CancellationToken cancellation) => await door.PlayerAsync(name, PanelApp.GiverOf(who), cancellation) switch
        {
            (false, _) => Off,
            (_, null) => Results.NotFound(new Trouble($"Nobody is called {name} here")),
            (_, { } found) => Results.Ok(found),
        });
        players.MapGet("/{name}/belongings", async (string name, ClaimsPrincipal who, DoorLine door, CancellationToken cancellation) =>
            await door.BelongingsAsync(name, PanelApp.GiverOf(who), cancellation) is { } owned ? Results.Ok(owned) : Off);
        players.MapGet("/{name}/earlier", async (string name, ClaimsPrincipal who, DoorLine door, CancellationToken cancellation) =>
            await door.EarlierAsync(name, PanelApp.GiverOf(who), cancellation) is { } earlier ? Results.Ok(earlier) : Off);
    }
}
