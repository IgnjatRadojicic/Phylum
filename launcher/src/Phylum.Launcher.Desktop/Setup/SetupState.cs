namespace Phylum.Launcher.Desktop.Setup;

internal enum SetupState
{
    Ready,
    Running,

    /// <summary>The player has to show where the game is.</summary>
    GameMissing,

    /// <summary>Something else went wrong. Trying again may help.</summary>
    Failed,
}
