using Phylum.Launcher.Application.Games;
using Phylum.Launcher.Application.Setup;
using Phylum.Launcher.Application.Tests.Games;

namespace Phylum.Launcher.Application.Tests.Setup;

public sealed class SetupServiceTests
{
    // There is one real stage so far. The numbers stand for those to come.
    private const SetupStage First = 0, Second = (SetupStage)1, Third = (SetupStage)2;

    private readonly Reports _reports = new();

    [Fact]
    public async Task Runs_the_steps_in_order_and_skips_what_is_done()
    {
        var steps = new[] { new Step(Third), new Step(First), new Step(Second) { IsDone = true } };
        var setup = new SetupService(steps);

        Assert.Null(await setup.RunAsync(_reports));
        Assert.Equal([First, Second, Third], setup.Stages);
        Assert.Equal([1, 1, 0], steps.Select(s => s.Runs));
        Assert.Equal([(First, 0), (First, 0.5), (First, 1), (Second, 1), (Third, 0), (Third, 0.5), (Third, 1)], _reports.All);
    }

    [Fact]
    public async Task Stops_at_a_step_that_fails_and_goes_on_from_there_the_next_time()
    {
        var steps = new[] { new Step(First), new Step(Second) { Error = SetupError.GameNotFound }, new Step(Third) };
        var setup = new SetupService(steps);

        Assert.Equal(SetupError.GameNotFound, await setup.RunAsync(_reports));
        Assert.Equal([1, 1, 0], steps.Select(s => s.Runs));
        Assert.Equal((Second, 0.5), _reports.All[^1]);

        steps[1].Error = null;
        Assert.Null(await setup.RunAsync(_reports));
        Assert.Equal([1, 2, 1], steps.Select(s => s.Runs));
    }

    [Fact]
    public async Task Can_be_cancelled_between_steps()
    {
        using var cancel = new CancellationTokenSource();
        var steps = new[] { new Step(First) { WhenRun = cancel.Cancel }, new Step(Second) };

        await Assert.ThrowsAsync<OperationCanceledException>(() => new SetupService(steps).RunAsync(_reports, cancel.Token));
        Assert.Equal(0, steps[1].Runs);
    }

    [Fact]
    public async Task Finding_the_game_is_done_once_it_was_found()
    {
        var folders = new MemoryGameFolders();
        var step = new FindGameStep(new GameService(folders, new MemorySettingsStore()));
        var setup = new SetupService([step]);

        Assert.Equal(SetupError.GameNotFound, await setup.RunAsync(_reports));

        folders.Suggested.Add("steam");
        folders.Games.Add("steam");
        Assert.Null(await setup.RunAsync(_reports));
        Assert.True(await step.IsDoneAsync(default));
    }

    private sealed class Step(SetupStage stage) : ISetupStep
    {
        public SetupStage Stage => stage;

        public bool IsDone { get; set; }

        public SetupError? Error { get; set; }

        public Action? WhenRun { get; init; }

        public int Runs { get; private set; }

        public Task<bool> IsDoneAsync(CancellationToken cancellation) => Task.FromResult(IsDone);

        public Task<SetupError?> RunAsync(IProgress<double> progress, CancellationToken cancellation)
        {
            Runs++;
            progress.Report(0.5);
            WhenRun?.Invoke();
            IsDone = Error is null;
            return Task.FromResult(Error);
        }
    }

    private sealed class Reports : IProgress<SetupProgress>
    {
        public List<(SetupStage, double)> All { get; } = [];

        public void Report(SetupProgress value) => All.Add((value.Stage, value.Fraction));
    }
}
