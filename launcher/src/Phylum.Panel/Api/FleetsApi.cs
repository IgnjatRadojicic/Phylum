using System.Security.Claims;
using Phylum.Panel.Accounts;
using Phylum.Panel.Server;
using Phylum.Switch;

namespace Phylum.Panel.Api;

internal sealed record FleetsForm(int Count);

/// <param name="Prepared">So many there can be: compose.yaml has made containers for them.</param>
/// <param name="Wanted">So many run after the next restart.</param>
/// <param name="MemoryEach">What one of them may take at most, in bytes. 0: nobody can tell.</param>
internal sealed record FleetsView(int Prepared, int Running, int Wanted, long MemoryEach);

/// <summary>How many fleets run. For an admin alone.</summary>
internal static class FleetsApi
{
    private const string Door = "door";

    public static void MapFleets(this WebApplication app)
    {
        var fleets = app.MapGroup("/api/fleets").RequireAuthorization(PanelApp.AdminOnly);
        fleets.MapGet("", async (SwitchLine line, ServerActs server, CancellationToken cancellation) => await LookAsync(line, server, cancellation) is { } view ? Results.Ok(view) : Off);
        fleets.MapPut("", async (FleetsForm form, ClaimsPrincipal who, SwitchLine line, ServerActs server, DiaryKeeper diary, CancellationToken cancellation) =>
        {
            if (await LookAsync(line, server, cancellation) is not { } before)
            {
                return Off;
            }
            if (form.Count < 1 || form.Count > before.Prepared)
            {
                return Results.BadRequest(new Trouble($"Between 1 and {before.Prepared}. For more, change COMPOSE_PROFILES in the file .env"));
            }
            await server.SetFleetsAsync(form.Count, cancellation);
            await diary.WriteAsync(who.Identity!.Name!, $"set the number of fleets to {form.Count}");
            return Results.Ok(before with { Wanted = form.Count });
        });
    }

    private static IResult Off => Results.Json(new Trouble("The switch does not answer"), statusCode: StatusCodes.Status503ServiceUnavailable);

    private static async Task<FleetsView?> LookAsync(SwitchLine line, ServerActs server, CancellationToken cancellation)
    {
        if (await line.StatusAsync(cancellation) is not { } status)
        {
            return null;
        }
        var fleets = status.Services.Where(one => one.Name != Door).ToList();
        return new FleetsView(fleets.Count, fleets.Count(one => one.IsRunning), Math.Min(await server.FleetsAsync(cancellation) ?? fleets.Count, fleets.Count), fleets.Select(one => one.MemoryLimit).DefaultIfEmpty().Max());
    }
}
