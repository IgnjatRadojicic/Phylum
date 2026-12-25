namespace Phylum.Launcher.Application.Playing;

public enum PlayStage
{
    StartingServer,
    StartingGame,
    Playing,

    /// <summary>The game is closed, and the server writes the last progress down.</summary>
    Saving,
}
