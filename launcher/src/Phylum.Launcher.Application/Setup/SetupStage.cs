namespace Phylum.Launcher.Application.Setup;

/// <summary>The parts of the first-time setup, in the order they run.</summary>
public enum SetupStage
{
    FindGame,
    UnpackGame,
    PrepareLevels,
    AddNewItems,

    /// <summary>Not of the setup itself: only if somebody wants the file for their server (<see cref="HostFilesService"/>).</summary>
    PackForHost,
}
