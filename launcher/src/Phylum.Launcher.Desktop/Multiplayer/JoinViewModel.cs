using CommunityToolkit.Mvvm.ComponentModel;
using CommunityToolkit.Mvvm.Input;
using Phylum.Launcher.Application.Friends;
using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Desktop.Play;
using Phylum.Launcher.Desktop.Profiles;
using Phylum.Launcher.Desktop.Shell;

namespace Phylum.Launcher.Desktop.Multiplayer;

/// <summary>Plays on a friend's server, with the code they sent.</summary>
internal sealed partial class JoinViewModel(JoinService service, ProfileService profileService, RestoreService restores, ProfilesViewModel profiles, DoorViewModel door, PlayViewModel play, InUse inUse, TimeProvider clock) : ObservableObject
{
    private bool _hasPlayed;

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
    [RelayCommand(CanExecute = nameof(HasCode), IncludeCancelCommand = true)]
    private async Task Join(CancellationToken cancellation)
    {
        if ((await profileService.GetAsync(cancellation)).Current is not { } profile)
        {
            return;
        }
        (Notice, IsProblem, _hasPlayed) = (null, false, false);
        IsOwnServerInTheWay = door.IsNeeded;
        if (IsOwnServerInTheWay || play.PlayCommand.IsRunning)
        {
            IsProblem = true;
            Notice = IsOwnServerInTheWay
                ? "Your own server is open. You can visit a friend once it is closed. Whoever is on it goes home."
                : "Your own game is running. Close it, then join your friend.";
            return;
        }
        Loss = null;
        var before = clock.GetUtcNow();
        using var use = inUse.Enter();
        try
        {
            var error = await service.JoinAsync(profile, Code, new Progress<JoinStage>(Show), cancellation);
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
        if (JoinCommand.IsRunning)
        {
            (Notice, CanGiveUp) = (Describe(stage), stage is JoinStage.Connecting or JoinStage.WaitingForHost);
            _hasPlayed |= stage is JoinStage.Playing;
        }
    }

    private bool HasCode() => !string.IsNullOrWhiteSpace(Code);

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
        JoinError.Full => "Your friend's server is full.",
        JoinError.OtherVersion => "You and your friend have different versions of Phylum. Both need the newest one.",
        JoinError.AlreadyPlaying => "Darkspore or another Phylum is running on this computer. Close it, then try again.",
        JoinError.NoEncryption => "The part for encrypted connections does not work on this computer. Install Phylum again.",
        JoinError.GameNotFound => "Darkspore is no longer in its folder. Restart the launcher to look for it again.",
        JoinError.GameDidNotStart => "Darkspore did not start. Try again, or let Steam check the game's files.",
        JoinError.ConnectionLost when !hasPlayed => "Your friend's server was closed, or the connection broke off.",
        JoinError.ConnectionLost => "The connection to your friend broke off. The last minutes of progress may be missing.",
        _ => throw new ArgumentOutOfRangeException(nameof(error), error, null),
    };
}
