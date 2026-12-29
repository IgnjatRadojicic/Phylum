using System.Security.Claims;
using Phylum.Panel.Accounts;
using Phylum.Panel.Server;
using Phylum.Server;
using Phylum.Switch;

namespace Phylum.Panel.Api;

/// <summary>
/// The server's backups. For an admin alone. They cannot be fetched here: the server's own key is in them, and nothing that a browser gets should
/// be enough to pose as the server.
/// </summary>
internal static class BackupsApi
{
    private const string MayStillHappen = "The server does not answer, and may still go back to this backup when it starts within the next 15 minutes. Look here again when it is on";

    private static IResult Off => Results.Json(new Trouble("The backups can only be seen while the server is on"), statusCode: StatusCodes.Status503ServiceUnavailable);

    public static void MapBackups(this WebApplication app)
    {
        var backups = app.MapGroup("/api/backups").RequireAuthorization(PanelApp.AdminOnly);
        backups.MapGet("", async (ClaimsPrincipal who, DoorLine door, CancellationToken cancellation) => await door.BackupsAsync([DeskTalk.Backups], PanelApp.GiverOf(who), cancellation) is { } answer ? Results.Ok(answer) : Off);
        backups.MapPost("", async (ClaimsPrincipal who, DoorLine door, DiaryKeeper diary, CancellationToken cancellation) =>
        {
            if (await door.BackupsAsync([DeskTalk.BackupNow], PanelApp.GiverOf(who), cancellation) is not { } answer)
            {
                return Off;
            }
            await diary.WriteAsync(who.Identity!.Name!, "made a backup");
            return Results.Ok(answer);
        });
        backups.MapPost("/{name}/restore", GoBackAsync);
    }

    /// <summary>The door notes it, and does it when it starts again.</summary>
    private static async Task<IResult> GoBackAsync(string name, ClaimsPrincipal who, DoorLine door, SwitchLine line, ServerActs server, DiaryKeeper diary)
    {
        var by = PanelApp.GiverOf(who);
        var status = await line.StatusAsync(CancellationToken.None);
        if (status is null || status.Doing is not null)
        {
            return Results.Conflict(new Trouble("The switch is still busy with the last order. Nothing has changed, so try again in a minute"));
        }
        // To its end, whoever closes the browser: half of it would be a wish without a restart
        if (!status.Services.Any(one => one is { Name: "door", IsRunning: true }))
        {
            return Off;
        }
        if (await door.BackupsAsync([DeskTalk.BackupRestore, name], by, CancellationToken.None) is null)
        {
            // Perhaps it has only answered too late. Then the wish is there, and the next restart would surprise everybody
            return Results.Conflict(new Trouble(await door.BackupsAsync([DeskTalk.BackupRestore], by, CancellationToken.None) is not null
                ? "That did not work, and nothing has changed: the server is just making a backup, or it cannot go back to this one" : MayStillHappen));
        }
        if (!await server.DoAsync(SwitchAct.Restart, CancellationToken.None))
        {
            // Somebody was quicker by a moment. The door has to forget it, or a restart next week would do it. But it may be closing already
            return Results.Conflict(new Trouble(await door.BackupsAsync([DeskTalk.BackupRestore], by, CancellationToken.None) is not null
                ? "The switch is still busy with the last order. Nothing has changed, so try again in a minute"
                : MayStillHappen));
        }
        await diary.WriteAsync(by.Name, $"went back to the backup {name}");
        return Results.Accepted();
    }
}
