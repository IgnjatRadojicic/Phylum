namespace Phylum.Launcher.Application.Games;

public enum GameError
{
    /// <summary>The game is in none of the usual places.</summary>
    NotFound,

    /// <summary>The folder that the player chose does not hold a complete game.</summary>
    NotTheGame,
}
