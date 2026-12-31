using Phylum.Launcher.Domain.Games;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Application.Playing;

/// <summary>The player's Darkspore, started so that it finds our server.</summary>
public interface IGameClient
{
    /// <summary>What would keep the game from starting, as far as that shows before. Null if nothing does.</summary>
    PlayError? FindProblem(GameInstallation game);

    /// <summary>Runs the game, and returns once it is closed.</summary>
    /// <param name="account">The account name to sign in with.</param>
    /// <param name="showsNewItems">Whether the game gets what <see cref="GameData.INewItemsFile"/> has made for it.</param>
    /// <param name="newTicket">Asked at each sign-in, so also when the game had lost its connection.</param>
    /// <param name="started">Called once the game runs.</param>
    /// <returns>Why it did not run, or null if it did.</returns>
    Task<PlayError?> RunAsync(GameInstallation game, ServerPorts ports, SaveKey account, bool showsNewItems, Func<Task<SignInTicket>> newTicket, Action started);
}
