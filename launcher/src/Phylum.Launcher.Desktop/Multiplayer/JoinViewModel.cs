using CommunityToolkit.Mvvm.ComponentModel;
using CommunityToolkit.Mvvm.Input;
using Phylum.Launcher.Application.Friends;
using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Desktop.Play;
using Phylum.Launcher.Desktop.Profiles;
using Phylum.Launcher.Desktop.Setup;
using Phylum.Launcher.Desktop.Shell;

namespace Phylum.Launcher.Desktop.Multiplayer;

/// <summary>Plays on a friend's server, with the code they sent.</summary>
internal sealed partial class JoinViewModel(JoinService service, ProfileService profileService, RestoreService restores, ProfilesViewModel profiles, DoorViewModel door, PlayViewModel play, SetupViewModel setup, InUse inUse, TimeProvider clock) : ObservableObject
{
    private bool _hasPlayed;
    private bool _isOver;

    [ObservableProperty]
    [NotifyCanExecuteChangedFor(nameof(JoinCommand))]
    public partial string Code { get; set; } = "";

    [ObservableProperty]
    public partial string? Notice { get; private set; }

    [ObservableProperty]
    public partial bool IsProblem { get; private set; }

    /// <summary>While our heroes are still here, so that nothing has to be brought back.</summary>
    [ObservableProperty]
    public partial bool CanGiveUp { get; private set; }

    /// <summary>Both would write to the same progress, so the own server has to be closed before a visit.</summary>
    [ObservableProperty]
    public partial bool IsOwnServerInTheWay { get; private set; }

    /// <summary>A host can send home less than came. Null if nothing is missing, or once the player has decided.</summary>
    [ObservableProperty]
    public partial LossViewModel? Loss { get; private set; }

    /// <summary>Until the game is closed and the progress is back here.</summary>
    [RelayCommand(CanExecute = nameof(CanJoin), IncludeCancelCommand = true)]
    private async Task Join(CancellationToken cancellation)
    {
        if ((await profileService.GetAsync(cancellation)).Current is not { } profile)
        {
            return;
        }
        (Notice, IsProblem, _hasPlayed, _isOver) = (null, false, false, false);
        // The own game first: closing the server would send friends home, and the game would still be in the way
        var isPlaying = play.PlayCommand.IsRunning;
        IsOwnServerInTheWay = door.IsNeeded && !isPlaying;
        if (isPlaying || IsOwnServerInTheWay)
        {
            IsProblem = true;
            Notice = isPlaying
                ? "Your own game is running. Close it, then join your friend."
                : "Your own server is open. You can visit a friend once it is closed. Whoever is on it goes home.";
            return;
        }
        Loss = null;
        var before = clock.GetUtcNow();
        using var use = inUse.Enter();
        try
        {
            var stages = new Progress<JoinStage>(Show);
            // Not on this thread: every packet of the game would wait for whatever the window does
            var error = await Task.Run(() => service.JoinAsync(profile, Code, stages, cancellation: cancellation), CancellationToken.None);
            _isOver = true;
            IsProblem = error is not null;
            Notice = error is { } reason ? Explain(reason, _hasPlayed) : "Back from your friend. Your progress is saved here.";
            if (error is null or JoinError.OldCode or JoinError.WrongCode or JoinError.HostSaidNo)
            {
                Code = "";  // Of no more use
            }
            if (await restores.FindLossAsync(profile, before, CancellationToken.None) is { } loss)
            {
                Loss = new LossViewModel(profile, loss, profiles, news => (Loss, Notice, IsProblem) = (null, news ?? Notice, news is null && IsProblem));
            }
        }
        catch (OperationCanceledException)
        {
            Notice = null;
        }
        catch
        {
            Notice = null;  // The window shows the fault itself
            throw;
        }
        finally
        {
            _isOver = true;
            CanGiveUp = false;
        }
        await profiles.RefreshAsync();
    }

    [RelayCommand]
    private async Task CloseOwnServerAndJoin()
    {
        IsOwnServerInTheWay = false;
        (Notice, IsProblem) = ("Closing your server", false);
        await door.CloseAsync();
        if (JoinCommand.CanExecute(null))
        {
            await JoinCommand.ExecuteAsync(null);
        }
    }

    private void Show(JoinStage stage)
    {
        // The last reports can come after the end
        if (!_isOver)
        {
            (Notice, CanGiveUp) = (Describe(stage), stage is JoinStage.Connecting or JoinStage.WaitingForHost);
            _hasPlayed |= stage is JoinStage.Playing;
        }
    }

    private bool CanJoin() => !string.IsNullOrWhiteSpace(Code) && setup.State == SetupState.Ready;

    private static string Describe(JoinStage stage) => stage switch
    {
        JoinStage.Connecting => "Looking for your friend's server",
        JoinStage.WaitingForHost => "Your friend has to let you in",
        JoinStage.SendingHeroes => "Taking your heroes along",
        JoinStage.StartingGame => "Starting the game",
        JoinStage.Playing => "The game is running on your friend's server",
        JoinStage.Saving => "Bringing your progress back",
        _ => throw new ArgumentOutOfRangeException(nameof(stage), stage, null),
    };

    private static string Explain(JoinError error, bool hasPlayed) => error switch
    {
        JoinError.WrongCode => "This is not a whole code. Copy it again, from the first letter to the last.",
        JoinError.OldCode => "This code has ended or is used. Ask your friend for a new one.",
        JoinError.NotReached => "Your friend's server does not answer. Is it still open? Their launcher shows if the router is in the way.",
        JoinError.HostSaidNo => "Your friend did not let you in.",
        JoinError.ServerChanged => "This server is not the one that you visited before. Ask its admin whether it was set up anew. If not, somebody poses as it.",
        JoinError.NotOnList => "This server lets in only players on its list. Its admin can see now that you want to join. Try again later.",
        JoinError.Banned => "You are banned on this server.",
        JoinError.NameTaken => "Another player has your name on this server. Choose another one.",
        JoinError.TooManyNew => "Too many new players came from your internet address lately. Try again tomorrow.",
        JoinError.TooManyNewThere => "Too many new players are joining this server right now. Try again in an hour.",
        JoinError.WrongRecoveryCode => "No account on this server has this recovery code.",
        JoinError.HasAccount => "This profile has an account on this server already. Use another profile to get the lost one back.",
        JoinError.Full => "Your friend's server is full.",
        JoinError.NotReady => "This server is still starting. Try again in a minute.",
        JoinError.OtherVersion => "You and your friend have different versions of Phylum. Both need the newest one.",
        JoinError.AlreadyPlaying => "Darkspore or another Phylum is running on this computer. Close it, then try again.",
        JoinError.PortTaken => "Another program on this computer has a port that the game needs. The log names the port.",
        JoinError.NoEncryption => "The part for encrypted connections does not work on this computer. Install Phylum again.",
        JoinError.GameNotFound => "Darkspore is no longer in its folder. Restart the launcher to look for it again.",
        JoinError.ProgramsMissing => "Some of Phylum's own files are missing. Install Phylum again.",
        JoinError.ProtonMissing => "Darkspore needs Proton on Linux. Install \"Proton Experimental\" in Steam, under Tools.",
        JoinError.OtherGameVersion => "Phylum does not know this version of Darkspore. It works with the one from Steam.",
        JoinError.GameDidNotStart => "Darkspore did not start. Try again, or let Steam check the game's files.",
        JoinError.ConnectionLost when !hasPlayed => "Your friend's server was closed, or the connection broke off.",
        JoinError.ConnectionLost => "The connection to your friend broke off. The last minutes of progress may be missing.",
        _ => throw new ArgumentOutOfRangeException(nameof(error), error, null),
    };
}
