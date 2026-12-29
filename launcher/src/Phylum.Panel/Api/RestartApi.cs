using System.Security.Claims;
using Phylum.Panel.Accounts;
using Phylum.Panel.Server;

namespace Phylum.Panel.Api;

internal sealed record RestartView(RestartPlan Plan, DateTimeOffset? NextAt);

/// <summary>The timed restart. For an admin alone.</summary>
internal static class RestartApi
{
    public static void MapRestarts(this WebApplication app)
    {
        var restarts = app.MapGroup("/api/restarts").RequireAuthorization(PanelApp.AdminOnly);
        restarts.MapGet("", LookAsync);
        restarts.MapPut("", async (RestartPlan plan, ClaimsPrincipal who, RestartClock clock, DiaryKeeper diary, CancellationToken cancellation) =>
        {
            if (!plan.IsValid)
            {
                return Results.BadRequest(new Trouble("That is no time, or no place that this panel knows"));
            }
            await clock.SetAsync(plan);
            await diary.WriteAsync(who.Identity!.Name!, plan.IsOn ? $"set the daily restart to {plan.Time}, {plan.Zone}" : "turned the daily restart off");
            return Results.Ok(await LookAsync(clock, cancellation));
        });
    }

    private static async Task<RestartView> LookAsync(RestartClock clock, CancellationToken cancellation)
    {
        var (plan, next) = await clock.GetAsync(cancellation);
        return new RestartView(plan, next);
    }
}
