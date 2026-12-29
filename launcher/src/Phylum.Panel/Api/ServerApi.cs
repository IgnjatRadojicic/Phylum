using System.Security.Claims;
using Microsoft.EntityFrameworkCore;
using Phylum.Panel.Accounts;
using Phylum.Panel.Server;
using Phylum.Switch;

namespace Phylum.Panel.Api;

/// <summary>What somebody who is signed in sees and does. Nothing here is open to others: that is the rule for all that does not say otherwise.</summary>
internal static class ServerApi
{
    private const int MostEntries = 200;

    public static void MapServer(this WebApplication app)
    {
        var server = app.MapGroup("/api/server");
        server.MapGet("", async (SwitchLine line, CancellationToken cancellation) =>
            await line.StatusAsync(cancellation) is { } status ? Results.Json(status, SwitchJson.Default.SwitchStatus) : Results.Json(new Trouble("The switch does not answer"), statusCode: StatusCodes.Status503ServiceUnavailable));
        server.MapGet("/log/{service}", async (string service, string? after, SwitchLine line, CancellationToken cancellation) =>
            await line.LogAsync(service, after, cancellation) is { } part ? Results.Json(part, SwitchJson.Default.LogPart) : Results.NotFound());
        server.MapGet("/hour", (Watch watch) => watch.LastHour);
        foreach (var (act, words) in new[] { (SwitchAct.Start, "started the server"), (SwitchAct.Stop, "stopped the server"), (SwitchAct.Restart, "restarted the server") })
        {
            server.MapPost($"/{act}", async (ClaimsPrincipal who, SwitchLine line, DiaryKeeper diary) =>
            {
                if (!await line.DoAsync(act))
                {
                    return Results.Conflict(new Trouble("That did not work: the switch is still busy with the last order, or it does not answer."));
                }
                await diary.WriteAsync(who.Identity!.Name!, words);
                return Results.Accepted();
            });
        }
        app.MapGet("/api/diary", (PanelDb db, CancellationToken cancellation) => db.Diary.AsNoTracking().OrderByDescending(entry => entry.Id).Take(MostEntries).ToListAsync(cancellation));
    }
}
