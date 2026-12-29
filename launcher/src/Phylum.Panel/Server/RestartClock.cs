using System.Text.Json;
using Microsoft.EntityFrameworkCore;
using Phylum.Panel.Accounts;
using Phylum.Server;
using Phylum.Switch;

namespace Phylum.Panel.Server;

/// <summary>Restarts the server when the host's plan says so, and tells the players before. Whether somebody has the page open does not matter.</summary>
internal sealed partial class RestartClock(IServiceScopeFactory scopes, SwitchLine line, DoorLine door, TimeProvider clock, ILogger<RestartClock> logger) : BackgroundService
{
    private const string OptionName = "RestartPlan", Who = "(daily restart)";  // Nobody can be called that: names have no brackets

    private static readonly TimeSpan LookEvery = TimeSpan.FromSeconds(5);

    /// <summary>The panel may have slept, such as a computer that was closed. What is so long past is left out, or it would restart in the middle of the day.</summary>
    private static readonly TimeSpan StillInTime = TimeSpan.FromMinutes(5);

    private static readonly int[] WarnBefore = [10, 5, 1];

    private readonly SemaphoreSlim _gate = new(1);
    private RestartPlan? _plan;
    private DateTimeOffset _next;
    private int _warned;

    public override void Dispose()
    {
        _gate.Dispose();
        base.Dispose();
    }

    /// <returns>And when it is the next time. Null: not at all.</returns>
    public async Task<(RestartPlan Plan, DateTimeOffset? Next)> GetAsync(CancellationToken cancellation)
    {
        await _gate.WaitAsync(cancellation);
        try
        {
            var plan = await PlanAsync();
            return (plan, plan.IsOn ? _next : null);
        }
        finally
        {
            _gate.Release();
        }
    }

    public async Task SetAsync(RestartPlan plan)
    {
        await _gate.WaitAsync();
        try
        {
            await using var scope = scopes.CreateAsyncScope();
            var db = scope.ServiceProvider.GetRequiredService<PanelDb>();
            var option = await db.Options.FindAsync(OptionName);
            if (option is null)
            {
                db.Options.Add(option = new PanelOption { Name = OptionName, Value = "" });
            }
            option.Value = JsonSerializer.Serialize(plan);
            await db.SaveChangesAsync();
            Take(plan);
        }
        finally
        {
            _gate.Release();
        }
    }

    /// <summary>Does what is due. Called every few seconds.</summary>
    internal async Task LookAsync(CancellationToken cancellation)
    {
        await _gate.WaitAsync(cancellation);
        try
        {
            if (!(await PlanAsync()).IsOn)
            {
                return;
            }
            var (plan, now) = (_plan!, clock.GetUtcNow());
            if (now >= _next)
            {
                var isInTime = now - _next < StillInTime;
                Take(plan);
                if (isInTime)
                {
                    await RestartAsync(cancellation);
                }
                return;
            }
            var minutes = (_next - now).TotalMinutes;
            var due = WarnBefore.Count(before => minutes <= before);
            if (due > _warned)
            {
                _warned = due;
                if (plan.Warns)
                {
                    var left = (int)Math.Ceiling(minutes);  // Not the number above: the plan may have been made only now
                    await door.OrderAsync(["say", left <= 1 ? "The server restarts in a minute. You keep your progress." : $"The server restarts in {left} minutes. You keep your progress."], new Giver(Who, IsAdmin: false), cancellation);
                }
            }
        }
        finally
        {
            _gate.Release();
        }
    }

    protected override async Task ExecuteAsync(CancellationToken stop)
    {
        try
        {
            while (true)
            {
                await Task.Delay(LookEvery, stop);
                try
                {
                    await LookAsync(stop);
                }
#pragma warning disable CA1031  // Such as a database that is busy. In five seconds it may work
                catch (Exception fault) when (!stop.IsCancellationRequested)
                {
                    LogFailed(fault);
                }
#pragma warning restore CA1031
            }
        }
        catch (OperationCanceledException)
        {
            // The program ends
        }
    }

    private async Task RestartAsync(CancellationToken cancellation)
    {
        // Somebody turned it off, and has a reason for it
        if (await line.StatusAsync(cancellation) is not { } status || !status.Services.Any(one => one.IsRunning))
        {
            return;
        }
        await using var scope = scopes.CreateAsyncScope();
        var isDone = await scope.ServiceProvider.GetRequiredService<ServerActs>().DoAsync(SwitchAct.Restart, cancellation);
        await scope.ServiceProvider.GetRequiredService<DiaryKeeper>().WriteAsync(Who, isDone ? "restarted the server" : "wanted to restart the server, but the switch was busy");
    }

    private async Task<RestartPlan> PlanAsync()
    {
        if (_plan is null)
        {
            await using var scope = scopes.CreateAsyncScope();
            var stored = await scope.ServiceProvider.GetRequiredService<PanelDb>().Options.AsNoTracking().FirstOrDefaultAsync(option => option.Name == OptionName);
            var plan = stored is null ? null : JsonSerializer.Deserialize<RestartPlan>(stored.Value);
            Take(plan is { IsValid: true } ? plan : RestartPlan.Usual);
        }
        return _plan!;
    }

    private void Take(RestartPlan plan) => (_plan, _next, _warned) = (plan, plan.NextAfter(clock.GetUtcNow()), 0);

    [LoggerMessage(LogLevel.Error, "The timed restart could not be looked after")]
    private partial void LogFailed(Exception fault);
}
