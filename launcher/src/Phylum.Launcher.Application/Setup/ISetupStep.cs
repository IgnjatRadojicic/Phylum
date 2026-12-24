namespace Phylum.Launcher.Application.Setup;

/// <summary>
/// One part of getting the computer ready to play. A step tells by itself whether its work is already there, so setup
/// can stop anywhere and simply run again.
/// </summary>
public interface ISetupStep
{
    SetupStage Stage { get; }

    /// <summary>Asked at every start of the launcher, so it has to be quick.</summary>
    Task<bool> IsDoneAsync(CancellationToken cancellation);

    /// <param name="progress">Takes how much of this step is done, from 0 to 1.</param>
    /// <returns>Why it could not be done, or null if it is.</returns>
    Task<SetupError?> RunAsync(IProgress<double> progress, CancellationToken cancellation);
}
