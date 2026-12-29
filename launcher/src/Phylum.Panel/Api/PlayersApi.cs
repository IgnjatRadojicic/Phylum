using Phylum.Panel.Server;

namespace Phylum.Panel.Api;

/// <summary>Who plays here. What is done about somebody goes as a command, so that all of it is in the diary in the same words.</summary>
internal static class PlayersApi
{
    private static IResult Off => Results.Json(new Trouble("The players can only be seen while the server is on"), statusCode: StatusCodes.Status503ServiceUnavailable);

    public static void MapPlayers(this WebApplication app)
    {
        app.MapGet("/api/players", async (string? search, DoorLine door, CancellationToken cancellation) => await door.PlayersAsync(search is { Length: > 64 } ? search[..64] : search, cancellation) is { } answer ? Results.Ok(answer) : Off);
        app.MapGet("/api/players/{name}/earlier", async (string name, DoorLine door, CancellationToken cancellation) => await door.EarlierAsync(name, cancellation) is { } earlier ? Results.Ok(earlier) : Off);
    }
}
