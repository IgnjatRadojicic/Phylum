using System.Security.Claims;
using Microsoft.EntityFrameworkCore;
using Phylum.Panel.Accounts;
using Phylum.Panel.Server;
using Phylum.Server;
using Phylum.Switch;

namespace Phylum.Panel.Api;

internal sealed record CommandForm(string? Command);

internal sealed record CommandAnswer(string Answer);

/// <summary>What somebody who is signed in sees and does. Nothing here is open to others: that is the rule for all that does not say otherwise.</summary>
internal static class ServerApi
{
    private const int MostEntries = 200, LongestCommand = 280;

    private static readonly char[] Spaces = [' ', '\t', '\r', '\n'];

    public static void MapServer(this WebApplication app)
    {
        var server = app.MapGroup("/api/server");
        server.MapGet("", async (SwitchLine line, CancellationToken cancellation) =>
            await line.StatusAsync(cancellation) is { } status ? Results.Json(status, SwitchJson.Default.SwitchStatus) : Results.Json(new Trouble("The switch does not answer"), statusCode: StatusCodes.Status503ServiceUnavailable));
        server.MapGet("/log/{service}", async (string service, string? after, SwitchLine line, CancellationToken cancellation) =>
            await line.LogAsync(service, after, cancellation) is { } part ? Results.Json(part, SwitchJson.Default.LogPart) : Results.NotFound())
            .RequireAuthorization(PanelApp.AdminOnly);  // They tell who came and went, when, and from which address
        server.MapGet("/hour", (Watch watch) => watch.LastHour);
        foreach (var (act, words) in new[] { (SwitchAct.Start, "started the server"), (SwitchAct.Stop, "stopped the server"), (SwitchAct.Restart, "restarted the server") })
        {
            server.MapPost($"/{act}", async (ClaimsPrincipal who, ServerActs server, DiaryKeeper diary, CancellationToken cancellation) =>
            {
                if (!await server.DoAsync(act, cancellation))
                {
                    return Results.Conflict(new Trouble("That did not work: the switch is still busy with the last order, or it does not answer."));
                }
                await diary.WriteAsync(who.Identity!.Name!, words);
                return Results.Accepted();
            });
        }
        server.MapPost("/command", CommandAsync);
        app.MapGet("/api/diary", (PanelDb db, CancellationToken cancellation) => db.Diary.AsNoTracking().OrderByDescending(entry => entry.Id).Take(MostEntries).ToListAsync(cancellation));
    }

    private static async Task<IResult> CommandAsync(CommandForm form, ClaimsPrincipal who, DoorLine door, DiaryKeeper diary, CancellationToken cancellation)
    {
        var words = (form.Command ?? "").Split(Spaces, StringSplitOptions.RemoveEmptyEntries);
        if (words.Length == 0 || !DeskTalk.Orders.Contains(words[0]))
        {
            return Results.BadRequest(new Trouble("There is no such command."));
        }
        var command = string.Join(' ', words);
        if (command.Length > LongestCommand || command.Any(char.IsControl))
        {
            return Results.BadRequest(new Trouble($"A command has {LongestCommand} letters at most."));
        }
        if (await door.OrderAsync(words, PanelApp.GiverOf(who), cancellation) is not { } answer)
        {
            return Results.Json(new Trouble("The server is off, or it does not answer."), statusCode: StatusCodes.Status503ServiceUnavailable);
        }
        await diary.WriteAsync(who.Identity!.Name!, $"gave the command: {command}");  // Not the answer: it can be a code to join with
        return Results.Ok(new CommandAnswer(answer));
    }
}
