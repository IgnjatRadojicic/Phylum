using System.Globalization;
using Avalonia.Threading;
using CommunityToolkit.Mvvm.ComponentModel;
using CommunityToolkit.Mvvm.Input;
using Phylum.Launcher.Application.Friends;
using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Desktop.Play;
using Phylum.Launcher.Desktop.Profiles;
using Phylum.Launcher.Desktop.Services;
using Phylum.Launcher.Desktop.Setup;
using Phylum.Launcher.Desktop.Shell;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Desktop.Multiplayer;

/// <summary>Plays on a friend's server with the code they sent, or on a server with accounts.</summary>
internal sealed partial class JoinViewModel(JoinService service, ProfileService profileService, RestoreService restores, ProfilesViewModel profiles, DoorViewModel door, PlayViewModel play, SetupViewModel setup, InUse inUse, IClipboardWriter clipboard, TimeProvider clock) : ObservableObject
{
    private bool _hasPlayed;
    private bool _isOver;

    /// <summary>Where we are going, or wanted to go.</summary>
    [ObservableProperty]
    public partial JoinTarget Target { get; private set; } = JoinTarget.Of("");

    /// <summary>What the player is asked right now. Null while there is nothing.</summary>
    [ObservableProperty]
    public partial JoinStep? Step { get; set; }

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

    /// <summary>The friend has let us in.</summary>
    [ObservableProperty]
    public partial bool IsIn { get; private set; }

    /// <summary>Until the game is closed and the progress is back here.</summary>
    /// <param name="to">Null: what is in the field for a friend's code.</param>
    [RelayCommand(CanExecute = nameof(CanJoin), IncludeCancelCommand = true)]
    private async Task Join(JoinTarget? to, CancellationToken cancellation)
    {
        var target = Target = to ?? JoinTarget.Of(Code);
        Step = null;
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
                ? "Your own game is running. Close it, then try again."
                : "Your own server is open. You can join another one once it is closed. Your friends on it are sent home.";
            return;
        }
        Loss = null;
        var before = clock.GetUtcNow();
        using var use = inUse.Enter();
        try
        {
            var stages = new Progress<JoinStage>(Show);
            // Not on this thread: every packet of the game would wait for whatever the window does
            HostWord? word = null;
            var wishes = target.IsServer ? WishesFor(target, said => word = said) : null;
            var error = await Task.Run(() => target.Friend is { } friend ? service.JoinAsync(profile, friend, stages, cancellation) : service.JoinAsync(profile, target.Code, stages, wishes, cancellation), CancellationToken.None);
            _isOver = true;
            IsProblem = error is not null;
            if (target.IsServer)
            {
                if (target.Code == Code)
                {
                    Code = "";  // A server's code is for one visit, and an address belongs into the other list
                }
                Notice = error is { } why ? ExplainServer(why, target.Name, _hasPlayed, word) : $"Back from {target.Name}. Your progress stays on that server.";
                AskAfter(error, target, target.As ?? profile.Name);
                return;  // Our own progress was not touched
            }
            Notice = error is { } reason ? Explain(reason, _hasPlayed) : $"Back from {target.Friend?.Name.Value ?? "your friend"}. Your progress is saved here.";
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
            (CanGiveUp, IsIn) = (false, false);
        }
        await profiles.RefreshAsync();
    }

    /// <summary>From a row of the list, before joining.</summary>
    public void AskForRecoveryCode(JoinTarget target, string? problem = null) => Step = new LostAccountStep(target, problem, Go, LeaveStepCommand);

    /// <summary>What the player can do about it.</summary>
    private void AskAfter(JoinError? error, JoinTarget target, ProfileName name)
    {
        switch (error)
        {
            case JoinError.NameTaken:
                Step = new NameStep(target, name, Go, LeaveStepCommand);
                break;
            case JoinError.ServerChanged:
                Step = new NewKeyStep(target, Go, LeaveStepCommand);
                break;
            case JoinError.WrongRecoveryCode:
                AskForRecoveryCode(target, Notice);
                break;
            default:
                return;
        }
        (Notice, IsProblem) = (null, false);  // The step says it
    }

    private void Go(JoinTarget target)
    {
        if (JoinCommand.CanExecute(target))
        {
            JoinCommand.Execute(target);
        }
    }

    [RelayCommand]
    private void LeaveStep() => Step = null;

    /// <summary>These are asked from other threads.</summary>
    private JoinWishes WishesFor(JoinTarget target, Action<HostWord> hear) => new()
    {
        Name = target.As,
        Recovery = target.Recovery,
        TrustsNewKey = target.TrustsNewKey,
        HostSays = hear,
        ChooseFleet = (menu, cancellation) => Dispatcher.UIThread.InvokeAsync(async () =>
        {
            using var step = new FleetStep(menu, target.Name, JoinCancelCommand);
            await AskAsync(step, step.Chosen, cancellation);
            return await step.Chosen;
        }),
        ShowRecoveryCode = (code, cancellation) => Dispatcher.UIThread.InvokeAsync(() =>
        {
            var step = new RecoveryCodeStep(target.Name, code, isBack: target.Recovery is not null, clipboard, JoinCancelCommand);
            return AskAsync(step, step.Written, cancellation);
        }),
    };

    private async Task AskAsync(JoinStep step, Task answer, CancellationToken cancellation)
    {
        (Step, CanGiveUp) = (step, true);
        try
        {
            await answer.WaitAsync(cancellation);
        }
        finally
        {
            if (Step == step)
            {
                Step = null;
            }
        }
    }

    [RelayCommand]
    private async Task CloseOwnServerAndJoin()
    {
        IsOwnServerInTheWay = false;
        (Notice, IsProblem) = ("Closing your server", false);
        await door.CloseAsync();
        if (JoinCommand.CanExecute(Target))
        {
            await JoinCommand.ExecuteAsync(Target);
        }
    }

    private void Show(JoinStage stage)
    {
        // The last reports can come after the end
        if (!_isOver)
        {
            (Notice, CanGiveUp) = (Target.IsServer ? DescribeServer(stage, Target.Name) : Describe(stage, Target.Friend?.Name.Value), stage is JoinStage.Connecting or JoinStage.WaitingForHost);
            IsIn |= !CanGiveUp;
            _hasPlayed |= stage is JoinStage.Playing;
        }
    }

    private bool CanJoin(JoinTarget? to) => (to is not null || !string.IsNullOrWhiteSpace(Code)) && setup.State == SetupState.Ready;

    private static string Describe(JoinStage stage, string? friend) => stage switch
    {
        JoinStage.Connecting => $"Looking for {friend ?? "your friend"}'s server",
        JoinStage.WaitingForHost => $"{friend ?? "Your friend"} has to let you in",
        JoinStage.SendingHeroes => "Taking your heroes along",
        JoinStage.StartingGame => "Starting the game",
        JoinStage.Playing => $"The game is running on {friend ?? "your friend"}'s server",
        JoinStage.Saving => "Bringing your progress back",
        _ => throw new ArgumentOutOfRangeException(nameof(stage), stage, null),
    };

    private static string DescribeServer(JoinStage stage, string server) => stage switch
    {
        JoinStage.Connecting => $"Looking for {server}",
        JoinStage.WaitingForHost or JoinStage.SendingHeroes => $"Signing in on {server}",
        JoinStage.Playing => $"The game is running on {server}",
        JoinStage.Saving => $"Leaving {server}",
        _ => Describe(stage, friend: null),
    };

    /// <summary>Where it is not the same as with a friend.</summary>
    private static string ExplainServer(JoinError error, string server, bool hasPlayed, HostWord? word) => error switch
    {
        JoinError.NotReached => $"{server} does not answer. It may be offline, or its address has changed. Its admin knows more.",
        JoinError.HostSaidNo => $"{server} did not let you in.",
        JoinError.OldCode => "This code has ended, or it was used already. Ask the admin for a new one.",
        JoinError.Banned => WithWord(word?.Until is { } until ? $"You are banned on {server} until {TimeOf(until)}." : $"You are banned on {server}.", word),
        JoinError.SentAway => WithWord(word?.Until is { } then ? $"An admin of {server} has sent you away. You can come back after {TimeOf(then)}." : $"An admin of {server} has sent you away. Your progress is stored there.", word),
        JoinError.Full => $"{server} is full. Try again later.",
        JoinError.OtherVersion => $"{server} and your Phylum have different versions. Look for an update under Settings. If there is none, the server is the older one.",
        JoinError.ConnectionLost when !hasPlayed => $"{server} was closed, or the connection broke off.",
        JoinError.ConnectionLost => $"The connection to {server} broke off. Your progress is stored there.",
        _ => Explain(error, hasPlayed),
    };

    /// <summary>The day only if it is another one.</summary>
    private static string TimeOf(DateTimeOffset time) =>
        time.ToLocalTime() is var here && here.Date == DateTimeOffset.Now.Date ? here.ToString("HH:mm", CultureInfo.InvariantCulture) : here.ToString("MMMM d, yyyy, HH:mm", CultureInfo.InvariantCulture);

    private static string WithWord(string text, HostWord? word) => word?.Text is { Length: > 0 } reason ? $"{text} The admin wrote: \"{reason}\"" : text;

    private static string Explain(JoinError error, bool hasPlayed) => error switch
    {
        JoinError.WrongCode => "This is not a whole code. Copy it again, from the first letter to the last.",
        JoinError.OldCode => "This code no longer works. Ask your friend for the new one.",
        JoinError.NotReached => "Your friend's server does not answer. Is it still open? Their launcher shows if the router is in the way.",
        JoinError.HostSaidNo => "Your friend did not let you in.",
        JoinError.ServerChanged => "This server has another key than at your first visit. Ask its admin whether it was set up anew.",
        JoinError.NotOnList => "This server only lets in players on its list. Its admin can now see that you want to join, so try again later.",
        JoinError.Banned => "You are banned on this server.",
        JoinError.SentAway => "You were sent away from this server.",
        JoinError.NameTaken => "Another player has your name on this server. Choose another one.",
        JoinError.TooManyNew => "Too many new players came from your internet address lately. Try again tomorrow.",
        JoinError.TooManyNewThere => "Too many new players are joining this server right now. Try again in an hour.",
        JoinError.WrongRecoveryCode => "No account on this server has this recovery code.",
        JoinError.HasAccount => "This profile has an account on this server already. Use another profile to get the lost one back.",
        JoinError.NotAFriend => "You are no longer friends on Phylum. Ask for a code if you want to become friends again.",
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
