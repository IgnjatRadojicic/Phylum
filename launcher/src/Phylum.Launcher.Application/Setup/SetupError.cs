namespace Phylum.Launcher.Application.Setup;

public enum SetupError
{
    /// <summary>The player has to install the game, or show where it is.</summary>
    GameNotFound,

    /// <summary>There is a Darkspore, but a later one than Phylum can play with.</summary>
    OnlyLaterGame,

    /// <summary>One of the game's files cannot be read.</summary>
    GameDamaged,

    /// <summary>The disk is full, or the launcher may not write to its folder.</summary>
    CannotWrite,

    /// <summary>Nothing we have thought of. The log says more.</summary>
    Unexpected,
}
