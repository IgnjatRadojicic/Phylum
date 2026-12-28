namespace Phylum.Launcher.Application.Playing;

/// <summary>Why the player could not play, or could not go on.</summary>
public enum PlayError
{
    GameNotFound,

    /// <summary>Another launcher is playing with the same saves.</summary>
    AlreadyPlaying,

    /// <summary>Files of the launcher itself are missing.</summary>
    ProgramsMissing,

    ServerDidNotStart,

    /// <summary>The server ended on its own, or had to be ended before it was done saving.</summary>
    ServerBroke,

    /// <summary>On Linux: there is no Proton and no Wine to run the game with.</summary>
    ProtonMissing,

    GameDidNotStart,

    /// <summary>Darkspore is still open from before, and there can be only one. A friend's server that closes leaves it open.</summary>
    GameIsOpen,

    /// <summary>The game's program is not the one that the launcher knows, so it was left alone.</summary>
    OtherGameVersion,
}
