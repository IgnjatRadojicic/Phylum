using System.Collections.ObjectModel;
using System.Net;
using Avalonia.Threading;
using CommunityToolkit.Mvvm.ComponentModel;
using CommunityToolkit.Mvvm.Input;
using Phylum.Launcher.Application.Friends;
using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Desktop.Profiles;
using Phylum.Launcher.Desktop.Services;
using Phylum.Launcher.Desktop.Setup;
using Phylum.Launcher.Desktop.Shell;
using Phylum.Launcher.Domain.Friends;

namespace Phylum.Launcher.Desktop.Multiplayer;

/// <summary>Opens the player's server to friends, and shows who is there.</summary>
internal sealed partial class DoorViewModel(HostService hosts, ProfileService profileService, ProfilesViewModel profiles, SetupViewModel setup, InUse inUse, IClipboardWriter clipboard)
    : ObservableObject
{
    private OpenServer? _server;
    private IDisposable? _use;
    private Task? _closing;

    /// <summary>Those who wait for an answer. The window shows them above every page.</summary>
    public ObservableCollection<QuestionViewModel> Questions { get; } = [];

    public ObservableCollection<VisitorViewModel> Visitors { get; } = [];

    [ObservableProperty]
    [NotifyCanExecuteChangedFor(nameof(OpenCommand))]
    public partial bool IsOpen { get; private set; }

    /// <summary>What is going on, or what went wrong.</summary>
    [ObservableProperty]
    public partial string? Notice { get; private set; }

    [ObservableProperty]
    public partial bool IsProblem { get; private set; }

    /// <summary>Empty once it has ended.</summary>
    [ObservableProperty]
    [NotifyCanExecuteChangedFor(nameof(CopyCodeCommand))]
    public partial string Code { get; private set; } = "";

    [ObservableProperty]
    public partial string CodeHint { get; private set; } = "";

    /// <summary>Which friends the code leads here. Somebody who counts on Tailscale sees at once if it is missing.</summary>
    [ObservableProperty]
    public partial string ReachHint { get; private set; } = "";

    /// <summary>What the router said, if the player has to know.</summary>
    [ObservableProperty]
    public partial string? RouterNotice { get; private set; }

    /// <summary>Its firewall asks when the server opens for the first time, and we cannot see the answer. Null elsewhere.</summary>
    public string? FirewallHint { get; } = OperatingSystem.IsWindows()
        ? "If Windows asks whether Phylum may use the network, allow it. Otherwise nobody can come in."
        : null;

    [RelayCommand(CanExecute = nameof(CanOpen))]
    private async Task Open()
    {
        if ((await profileService.GetAsync()).Current is not { } profile)
        {
            return;
        }
        (Notice, IsProblem) = ("Opening your server", false);
        _use = inUse.Enter();
        try
        {
            // Asking the router takes a few seconds
            var result = await Task.Run(() => hosts.OpenAsync(profile, AskAsync));
            if (result.IsSuccess)
            {
                _server = result.Value;
                _server.Door.Changed += RefreshLater;
                _server.Broke += BreakLater;
                RouterNotice = Explain(_server.Door.Router, _server.Door.Port);
                IsOpen = true;
                await NewCode();
                Refresh();
            }
            (Notice, IsProblem) = result.IsSuccess ? (null, false) : (Explain(result.Error.Value), true);
        }
        catch
        {
            Notice = null;  // The window shows the fault itself
            throw;
        }
        finally
        {
            if (!IsOpen)
            {
                EndUse();
            }
        }
    }

    /// <summary>Sends every friend their progress, then ends the server unless the player's own game still runs.</summary>
    /// <remarks>Asked again meanwhile, such as by quitting, it is the same goodbye: whoever waits for it waits to its end.</remarks>
    [RelayCommand]
    public Task CloseAsync()
    {
        if (_closing is null or { IsCompleted: true })
        {
            _closing = SayGoodbyeAsync();
        }
        return _closing;
    }

    private async Task SayGoodbyeAsync()
    {
        if (OpenCommand.ExecutionTask is { IsCompleted: false } opening)
        {
            await opening.ConfigureAwait(ConfigureAwaitOptions.ContinueOnCapturedContext | ConfigureAwaitOptions.SuppressThrowing);
        }
        if (_server is not { } server)
        {
            return;
        }
        _server = null;
        Notice = "Closing your server. Your friends get their progress first, which can take up to a minute";
        server.Door.Changed -= RefreshLater;
        RefuseAll();
        try
        {
            await Task.Run(async () => await server.DisposeAsync());
        }
        finally
        {
            Leave(null);
        }
    }

    private void BreakLater() => Dispatcher.UIThread.Post(Break);

    private void Break()
    {
        if (_server is { } server)  // Not while it is being closed anyway
        {
            _server = null;
            server.Door.Changed -= RefreshLater;
            RefuseAll();
            Leave("The game server stopped unexpectedly, and your friends were sent home. The last minutes of progress may be missing.");
        }
    }

    private void RefuseAll()
    {
        foreach (var question in Questions.ToList())
        {
            question.RefuseCommand.Execute(null);
        }
    }

    private void Leave(string? problem)
    {
        (Notice, IsProblem, Code, IsOpen) = (problem, problem is not null, "", false);
        Visitors.Clear();
        EndUse();
    }

    /// <summary>The one before stops working.</summary>
    [RelayCommand]
    private async Task ReplaceCode()
    {
        await NewCode();
        CodeHint = "This is a new code. The old one no longer works, but friends who were in already can come back without a code.";
    }

    private async Task NewCode()
    {
        if (_server is { } server)
        {
            var invitation = await server.Door.InviteAsync();
            Code = invitation.ToCode();
            ReachHint = Explain(invitation.Places, server.Door.Router);
            CodeHint = "It works for all your friends until you close your server, and you are asked before anybody comes in. Whoever you add as a friend needs no code the next time. Send it only to friends, because it shows your internet address.";
        }
    }

    [RelayCommand(CanExecute = nameof(HasCode))]
    private async Task CopyCode()
    {
        await clipboard.CopyAsync(Code);
        CodeHint = "Copied. Now send it to your friends in a private message. One code works for all of them.";
    }

    private bool HasCode => Code.Length > 0;

    /// <summary>From the click on open until the last goodbye: ending the launcher then would leave the server behind.</summary>
    public bool IsNeeded => IsOpen || OpenCommand.IsRunning;

    // The setup would replace the data under a server that runs
    private bool CanOpen() => !IsOpen && setup.State == SetupState.Ready;

    /// <summary>Called from the connection's own threads.</summary>
    private async Task<HostAnswer> AskAsync(Visitor visitor, CancellationToken cancellation)
    {
        var question = await Dispatcher.UIThread.InvokeAsync(() =>
        {
            var asked = new QuestionViewModel(visitor, profiles.ImageOf(visitor.Picture));
            Questions.Add(asked);
            return asked;
        });
        try
        {
            return await question.AnswerAsync(cancellation);
        }
        finally
        {
            await Dispatcher.UIThread.InvokeAsync(() => Questions.Remove(question));
        }
    }

    /// <summary>If they are here.</summary>
    public async Task SendHomeAsync(KeyFingerprint friend)
    {
        if (_server is { } server && server.Door.Visitors.Any(visitor => visitor.Key == friend))
        {
            await server.Door.RemoveAsync(friend);
        }
    }

    private void RefreshLater() => Dispatcher.UIThread.Post(Refresh);

    private void Refresh()
    {
        if (_server is not { } server)
        {
            return;
        }
        if (HasCode && !server.Door.HasCode)
        {
            Code = "";
            CodeHint = "You refused three players in a row, so the code has ended. It may have got into the wrong hands. Click \"Replace code\" for a new one.";
        }
        Visitors.Clear();
        foreach (var visitor in server.Door.Visitors)
        {
            Visitors.Add(new VisitorViewModel(visitor, profiles.ImageOf(visitor.Picture), () => server.Door.RemoveAsync(visitor.Key)));
        }
    }

    private void EndUse()
    {
        _use?.Dispose();
        _use = null;
    }

    private static string Explain(IReadOnlyList<IPEndPoint> places, RouterAnswer router)
    {
        var ways = places.Select(Ways.Of).Distinct().Order().Select(way => way switch
        {
            Way.Internet => router == RouterAnswer.Open ? "the internet" : "the internet, once the port is open",
            Way.Home => "your home network",
            Way.Tool => "Tailscale or a similar network",
            _ => throw new InvalidOperationException($"No text for {way}."),
        });
        return $"This code leads to you through: {string.Join("; ", ways)}.";
    }

    private static string? Explain(RouterAnswer answer, int port) => answer switch
    {
        RouterAnswer.Open => null,
        RouterAnswer.ByHand => $"Your router did not open the way by itself. For friends outside your home, open the UDP port {port} in the router's settings and lead it to this computer.",
        RouterAnswer.Shared => "Friends outside your home cannot reach you: your internet provider or phone shares one address among many. Friends in your home network can, and so can friends in a network such as Tailscale: start it first, then open your server again. Or let a friend open the server.",
        RouterAnswer.SecondRouter => $"Your router stands behind another one. If that one is yours as well, open the UDP port {port} there too and lead it to your router. If it is your provider's or a phone's, use a network such as Tailscale, or let a friend open the server.",
        _ => throw new ArgumentOutOfRangeException(nameof(answer), answer, null),
    };

    private static string Explain(HostError error) => error switch
    {
        HostError.ServerDidNotStart => "The game server did not start. Try again, or restart the computer.",
        HostError.AlreadyPlaying => "Your progress is in use right now: by a visit to a friend, or by another Phylum on this computer. End that first.",
        HostError.NoEncryption => "The part for encrypted connections does not work on this computer. Install Phylum again.",
        _ => throw new ArgumentOutOfRangeException(nameof(error), error, null),
    };
}
