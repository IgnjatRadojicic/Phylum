namespace Phylum.Launcher.Application.Games;

public enum GameError
{
    /// <summary>The game is in none of the usual places.</summary>
    NotFound,

    /// <summary>The folder that the player chose does not hold a complete game.</summary>
    NotTheGame,

    /// <summary>It holds a later game than Phylum can play with. It is remembered for the looks it has.</summary>
    LaterGame,
}
