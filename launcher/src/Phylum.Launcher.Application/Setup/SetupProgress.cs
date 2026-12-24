namespace Phylum.Launcher.Application.Setup;

/// <param name="Fraction">How much of this stage is done, from 0 to 1.</param>
public readonly record struct SetupProgress(SetupStage Stage, double Fraction);
