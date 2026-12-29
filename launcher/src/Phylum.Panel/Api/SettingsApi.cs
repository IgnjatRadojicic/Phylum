using System.Security.Claims;
using Phylum.Panel.Accounts;
using Phylum.Panel.Server;
using Phylum.Server;

namespace Phylum.Panel.Api;

/// <summary>For an admin alone.</summary>
internal static class SettingsApi
{
    private static IResult Off => Results.Json(new Trouble("The settings can only be read and changed while the server is on"), statusCode: StatusCodes.Status503ServiceUnavailable);

    public static void MapSettings(this WebApplication app)
    {
        var settings = app.MapGroup("/api/settings").RequireAuthorization(PanelApp.AdminOnly);
        settings.MapGet("", async (DoorLine door, CancellationToken cancellation) => await door.SettingsAsync(null, cancellation) is { } answer ? Results.Ok(answer) : Off);
        settings.MapPut("", async (HostSettings wanted, ClaimsPrincipal who, DoorLine door, DiaryKeeper diary, CancellationToken cancellation) =>
        {
            if (await door.SettingsAsync(null, cancellation) is not { } before || await door.SettingsAsync(wanted, CancellationToken.None) is not { } answer)
            {
                return Off;
            }
            if (answer.Problems.Count == 0 && ChangesBetween(before.Settings, answer.Settings) is { Count: > 0 } changes)
            {
                await diary.WriteAsync(who.Identity!.Name!, $"changed the settings: {string.Join(", ", changes)}");
            }
            return Results.Ok(answer);
        });
    }

    private static List<string> ChangesBetween(HostSettings one, HostSettings other)
    {
        var (before, after) = (DeskJson.ToObject(one), DeskJson.ToObject(other));
        return [.. after.Where(part => !System.Text.Json.Nodes.JsonNode.DeepEquals(before[part.Key], part.Value)).Select(part => part.Key)];
    }
}
