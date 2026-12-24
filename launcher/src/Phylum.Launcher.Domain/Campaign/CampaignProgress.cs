namespace Phylum.Launcher.Domain.Campaign;

/// <summary>How far a player has come: 18 worlds of four planets each, after the tutorial.</summary>
public sealed record CampaignProgress(bool IsTutorialDone, int LevelsDone)
{
    public const int LevelCount = 72;

    private const int PlanetsPerWorld = 4;

    public bool IsFinished => LevelsDone >= LevelCount;

    /// <summary>The first level not finished yet, such as "1-4". Null once there is none.</summary>
    public string? NextLevel => IsFinished ? null : $"{(LevelsDone / PlanetsPerWorld) + 1}-{(LevelsDone % PlanetsPerWorld) + 1}";
}
