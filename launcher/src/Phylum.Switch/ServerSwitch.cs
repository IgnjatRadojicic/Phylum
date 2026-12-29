using System.Globalization;
using System.Text.RegularExpressions;

namespace Phylum.Switch;

/// <summary>
/// Turns the server on and off, all of it together, and tells how it is. It knows nothing else, and only the door and the fleets of its own
/// project: whoever breaks into the panel gets no more than these words, and not the computer.
/// </summary>
internal sealed partial class ServerSwitch(Docker docker, string project, ILogger<ServerSwitch> logger) : BackgroundService
{
    private const string Door = "door";
    private const int MostLines = 300, LongestLine = 500;

    private static readonly TimeSpan LookEvery = TimeSpan.FromSeconds(3), DoorEnds = TimeSpan.FromSeconds(120), FleetEnds = TimeSpan.FromSeconds(80);

    private readonly Lock _gate = new();
    private volatile SwitchStatus _now = new([]);
    private SwitchAct? _doing;
    private string? _problem;
    private Task _acting = Task.CompletedTask;

    public SwitchStatus Now
    {
        get
        {
            lock (_gate)
            {
                return _now with { Doing = _doing, Problem = _problem };
            }
        }
    }

    /// <param name="fleets">So many of them are to run, those with the lowest numbers. Null: all that there are.</param>
    /// <returns>False if it is still busy with the last one.</returns>
    public bool TryDo(SwitchAct act, int? fleets)
    {
        lock (_gate)
        {
            if (_doing is not null)
            {
                return false;
            }
            (_doing, _problem) = (act, null);
            _acting = DoAsync(act, fleets);
            return true;
        }
    }

    /// <returns>Null if there is no such part of the server.</returns>
    public async Task<LogPart?> LogAsync(string service, string? after, CancellationToken cancellation)
    {
        if (!IsOurs(service) || (await docker.ListAsync(project, cancellation)).FirstOrDefault(one => one.Service == service) is not { } container)
        {
            return null;
        }
        after = after is not null && Moment().IsMatch(after) ? after : null;
        var lines = new List<LogLine>();
        foreach (var line in await docker.LogAsync(container.Id, after, MostLines, cancellation))
        {
            var end = line.IndexOf(' ', StringComparison.Ordinal);
            if (end > 0 && DateTimeOffset.TryParse(line.AsSpan(0, end), CultureInfo.InvariantCulture, DateTimeStyles.AssumeUniversal, out var at))
            {
                after = NextAfter(line[..end]);
                lines.Add(new LogLine(at, Clean(line[(end + 1)..])));
            }
        }
        return new LogPart(lines, after ?? "");
    }

    protected override async Task ExecuteAsync(CancellationToken stop)
    {
        try
        {
            for (var isWell = true; ;)
            {
                try
                {
                    _now = new SwitchStatus(await LookAsync(stop));
                    isWell = true;
                }
                catch (HttpRequestException fault)
                {
                    if (isWell)
                    {
                        LogNoDocker(fault);
                    }
                    isWell = false;
                }
                await Task.Delay(LookEvery, stop);
            }
        }
        catch (OperationCanceledException)
        {
            await _acting;
        }
    }

    private async Task<IReadOnlyList<ServiceStatus>> LookAsync(CancellationToken cancellation)
    {
        var all = (await docker.ListAsync(project, cancellation)).Where(one => IsOurs(one.Service)).OrderBy(one => one.Service, StringComparer.Ordinal);
        return await Task.WhenAll(all.Select(async one =>
        {
            if (!one.IsRunning)
            {
                return new ServiceStatus(one.Service, false);
            }
            try
            {
                var use = docker.UseOfAsync(one.Id, cancellation);
                var since = await docker.StartedAtAsync(one.Id, cancellation);
                var (processor, memory, limit) = await use;
                return new ServiceStatus(one.Service, since is not null, since, processor, memory, limit);
            }
            catch (HttpRequestException)
            {
                return new ServiceStatus(one.Service, false);  // It went away at this moment
            }
        }));
    }

    private async Task DoAsync(SwitchAct act, int? count)
    {
        await Task.Yield();
        string? problem = null;
        try
        {
            LogDoing(act);
            var all = (await docker.ListAsync(project, CancellationToken.None)).Where(one => IsOurs(one.Service)).ToList();
            var (door, fleets) = (all.Where(one => one.Service == Door), all.Where(one => one.Service != Door).OrderBy(one => one.Service, StringComparer.Ordinal).ToList());
            if (act is SwitchAct.Stop or SwitchAct.Restart)
            {
                // The door first: it sends everybody home, and only then has it all of their progress
                await Task.WhenAll(door.Select(one => docker.StopAsync(one.Id, DoorEnds, CancellationToken.None)));
                await Task.WhenAll(fleets.Select(one => docker.StopAsync(one.Id, FleetEnds, CancellationToken.None)));
            }
            if (act is SwitchAct.Start or SwitchAct.Restart)
            {
                await Task.WhenAll(fleets.Take(count ?? fleets.Count).Select(one => docker.StartAsync(one.Id, CancellationToken.None)));
                await Task.WhenAll(door.Select(one => docker.StartAsync(one.Id, CancellationToken.None)));
            }
            _now = new SwitchStatus(await LookAsync(CancellationToken.None));
            LogDone(act);
        }
#pragma warning disable CA1031  // Nobody waits for this one. The panel shows it
        catch (Exception fault)
        {
            LogFailed(fault, act);
            problem = "Docker did not do it. The log of the container \"switch\" says why.";
        }
#pragma warning restore CA1031
        lock (_gate)
        {
            (_doing, _problem) = (null, problem);
        }
    }

    private static bool IsOurs(string service) => service == Door || FleetName().IsMatch(service);

    /// <summary>A nanosecond later, or the last line would come again with each question.</summary>
    private static string NextAfter(string stamp)
    {
        var point = stamp.IndexOf('.', StringComparison.Ordinal);
        var digits = point < 0 ? "" : stamp[(point + 1)..].TrimEnd('Z');
        var nanos = long.Parse(digits.PadRight(9, '0')[..9], NumberStyles.None, CultureInfo.InvariantCulture) + 1;
        // Without the fraction: .NET knows only seven digits of it, and would round up into the next second
        var seconds = DateTimeOffset.Parse(point < 0 ? stamp : stamp[..point] + 'Z', CultureInfo.InvariantCulture, DateTimeStyles.AssumeUniversal).ToUnixTimeSeconds() + nanos / 1_000_000_000;
        return string.Create(CultureInfo.InvariantCulture, $"{seconds}.{nanos % 1_000_000_000:D9}");
    }

    /// <summary>A fleet that was broken into could write anything, such as codes that change what a terminal shows.</summary>
    private static string Clean(string line) =>
        string.Concat(line.Where(letter => !char.IsControl(letter) && char.GetUnicodeCategory(letter) != UnicodeCategory.Format).Take(LongestLine));

    [GeneratedRegex(@"\Afleet-[1-9]\z")]
    private static partial Regex FleetName();

    [GeneratedRegex(@"\A[0-9]{1,12}\.[0-9]{9}\z")]
    private static partial Regex Moment();

    [LoggerMessage(LogLevel.Information, "{Act} was asked for")]
    private partial void LogDoing(SwitchAct act);

    [LoggerMessage(LogLevel.Information, "{Act} is done")]
    private partial void LogDone(SwitchAct act);

    [LoggerMessage(LogLevel.Error, "{Act} did not work")]
    private partial void LogFailed(Exception fault, SwitchAct act);

    [LoggerMessage(LogLevel.Error, "Docker does not answer")]
    private partial void LogNoDocker(Exception fault);
}
