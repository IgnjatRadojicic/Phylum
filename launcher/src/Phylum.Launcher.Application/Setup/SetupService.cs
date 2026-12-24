namespace Phylum.Launcher.Application.Setup;

/// <summary>Runs the setup steps in the order of their stages.</summary>
public sealed class SetupService(IEnumerable<ISetupStep> steps)
{
    private readonly ISetupStep[] _steps = [.. steps.OrderBy(s => s.Stage)];

    public IReadOnlyList<SetupStage> Stages => [.. _steps.Select(s => s.Stage)];

    /// <summary>
    /// Does what is not done yet, and stops at the first step that fails. A step is asked only once those before it are
    /// done, because it may build on them.
    /// </summary>
    /// <returns>Why the setup could not be finished, or null if everything is ready.</returns>
    public async Task<SetupError?> RunAsync(IProgress<SetupProgress> progress, CancellationToken cancellation = default)
    {
        foreach (var step in _steps)
        {
            cancellation.ThrowIfCancellationRequested();
            if (!await step.IsDoneAsync(cancellation))
            {
                progress.Report(new SetupProgress(step.Stage, 0));
                if (await step.RunAsync(new StageProgress(step.Stage, progress), cancellation) is { } error)
                {
                    return error;
                }
            }
            progress.Report(new SetupProgress(step.Stage, 1));
        }
        return null;
    }

    // Not Progress<double>: that one reports later and on another thread, so a late 0.9 could come after the 1
    private sealed class StageProgress(SetupStage stage, IProgress<SetupProgress> whole) : IProgress<double>
    {
        public void Report(double value) => whole.Report(new SetupProgress(stage, Math.Clamp(value, 0, 1)));
    }
}
