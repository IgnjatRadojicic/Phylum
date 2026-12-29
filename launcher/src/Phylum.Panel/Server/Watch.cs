namespace Phylum.Panel.Server;

/// <summary>One moment of the last hour, over all parts of the server.</summary>
internal sealed record Moment(DateTimeOffset At, double Processor, double Memory);

/// <summary>Remembers how much the server used in the last hour, whether somebody looks or not.</summary>
internal sealed class Watch(SwitchLine line, TimeProvider clock) : BackgroundService
{
    public static readonly TimeSpan Every = TimeSpan.FromSeconds(15);

    private const int Most = 240;

    private readonly Lock _gate = new();
    private readonly Queue<Moment> _moments = new();

    public IReadOnlyList<Moment> LastHour
    {
        get
        {
            lock (_gate)
            {
                return [.. _moments];
            }
        }
    }

    protected override async Task ExecuteAsync(CancellationToken stop)
    {
        try
        {
            while (true)
            {
                if (await line.StatusAsync(stop) is { Services.Count: > 0 } status)
                {
                    lock (_gate)
                    {
                        _moments.Enqueue(new Moment(clock.GetUtcNow(), Math.Round(status.Services.Sum(one => one.Processor), 1), Math.Round(status.Services.Sum(one => one.Memory) / 1048576.0)));
                        if (_moments.Count > Most)
                        {
                            _moments.Dequeue();
                        }
                    }
                }
                await Task.Delay(Every, clock, stop);
            }
        }
        catch (OperationCanceledException)
        {
            // The program ends
        }
    }
}
