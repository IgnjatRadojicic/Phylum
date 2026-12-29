using System.Collections.ObjectModel;
using System.Globalization;
using System.Windows.Input;
using Avalonia.Threading;
using CommunityToolkit.Mvvm.ComponentModel;
using CommunityToolkit.Mvvm.Input;
using Phylum.Launcher.Application.Friends;
using Phylum.Launcher.Application.Servers;
using Phylum.Launcher.Desktop.Services;
using Phylum.Launcher.Domain.Profiles;
using Phylum.Launcher.Domain.Servers;

namespace Phylum.Launcher.Desktop.Multiplayer;

/// <summary>Something that the player has to say or read on the way to a server. It takes the page's place meanwhile.</summary>
/// <param name="back">Leaves it.</param>
internal abstract class JoinStep(string title, ICommand back) : ObservableObject
{
    public string Title => title;

    public ICommand BackCommand => back;
}

/// <summary>Adds a server to the list.</summary>
internal sealed partial class AddServerStep(SavedServerService service, Action<SavedServer> added, ICommand back) : JoinStep("Add a server", back)
{
    [ObservableProperty]
    [NotifyCanExecuteChangedFor(nameof(AddCommand))]
    public partial string Address { get; set; } = "";

    [ObservableProperty]
    public partial string Name { get; set; } = "";

    [ObservableProperty]
    public partial string? Problem { get; private set; }

    [RelayCommand(CanExecute = nameof(CanAdd))]
    private async Task Add()
    {
        var result = await service.AddAsync(Address, Name);
        Problem = result.Error switch
        {
            null => null,
            SavedServerError.NoAddress => "This is not a whole address. It looks like play.example.com, sometimes with a colon and a number after it.",
            SavedServerError.InvalidName => $"This name does not work. Take up to {ServerName.MaxLength} letters, digits and spaces.",
            SavedServerError.IsThere => "This server is already in your list.",
            _ => throw new InvalidOperationException($"No text for {result.Error}."),
        };
        if (result.IsSuccess)
        {
            added(result.Value);
        }
    }

    private bool CanAdd() => !string.IsNullOrWhiteSpace(Address);
}

/// <summary>The server has more than one fleet.</summary>
internal sealed partial class FleetStep : JoinStep, IDisposable
{
    private readonly FleetMenu _menu;
    private readonly TaskCompletionSource<int> _chosen = new(TaskCreationOptions.RunContinuationsAsynchronously);

    public FleetStep(FleetMenu menu, string server, ICommand back) : base("Choose a fleet", back)
    {
        _menu = menu;
        Text = $"{server} has more than one fleet. You only meet players of your own fleet, so look for your friends first.";
        IsAgain = menu.IsAgain;
        Refresh();
        menu.Changed += OnChanged;
    }

    public string Text { get; }

    /// <summary>What they chose a moment ago was full by then, or gone.</summary>
    public bool IsAgain { get; }

    public ObservableCollection<FleetViewModel> Fleets { get; } = [];

    [ObservableProperty]
    public partial bool IsFull { get; private set; }

    /// <summary>The number of the fleet.</summary>
    public Task<int> Chosen => _chosen.Task;

    [RelayCommand]
    private void Choose(FleetViewModel fleet) => _chosen.TrySetResult(fleet.Id);

    public void Dispose() => _menu.Changed -= OnChanged;

    private void OnChanged() => Dispatcher.UIThread.Post(Refresh);

    /// <summary>Changes the rows that are there and does not make new ones, or a click could hit another fleet or none.</summary>
    private void Refresh()
    {
        var fleets = _menu.Fleets;
        for (var k = Fleets.Count - 1; k >= 0; k--)
        {
            if (fleets.All(fleet => fleet.Id != Fleets[k].Id))
            {
                Fleets.RemoveAt(k);
            }
        }
        for (var k = 0; k < fleets.Count; k++)
        {
            var row = Fleets.FirstOrDefault(row => row.Id == fleets[k].Id);
            if (row is null)
            {
                Fleets.Insert(Math.Min(k, Fleets.Count), row = new FleetViewModel(fleets[k].Id));
            }
            row.Show(fleets[k], isLast: fleets[k].Id == _menu.Last);
        }
        IsFull = fleets.All(fleet => fleet.IsFull);
    }
}

internal sealed partial class FleetViewModel(int id) : ObservableObject
{
    public int Id => id;

    [ObservableProperty]
    public partial string Name { get; private set; } = "";

    [ObservableProperty]
    public partial string Players { get; private set; } = "";

    [ObservableProperty]
    public partial string Count { get; private set; } = "";

    [ObservableProperty]
    public partial bool HasRoom { get; private set; }

    /// <summary>Where the player was before.</summary>
    [ObservableProperty]
    public partial bool IsLast { get; private set; }

    public void Show(FleetInfo fleet, bool isLast)
    {
        (Name, HasRoom, IsLast) = (fleet.Name, !fleet.IsFull, isLast);
        Players = fleet.Players.Count == 0 ? "No players yet" : string.Join(", ", fleet.Players);
        Count = $"{fleet.Players.Count} / {fleet.Places}";
    }
}

/// <summary>The recovery code of an account. It is shown only here, and the game waits for it.</summary>
/// <param name="isBack">The player has just got the account back, which uses up the code that did it.</param>
internal sealed partial class RecoveryCodeStep(string server, string code, bool isBack, IClipboardWriter clipboard, ICommand back) : JoinStep("Your recovery code", back)
{
    private readonly TaskCompletionSource _written = new(TaskCreationOptions.RunContinuationsAsynchronously);

    public string Code => code;

    public string Text { get; } = isBack
        ? $"You have your account on {server} back. The code that you typed does not work anymore, so here is a new one."
        : $"You have an account on {server} now. It needs no password, because your profile signs you in.";

    public Task Written => _written.Task;

    [ObservableProperty]
    public partial bool IsCopied { get; private set; }

    [RelayCommand]
    private async Task Copy()
    {
        await clipboard.CopyAsync(code);
        IsCopied = true;
    }

    [RelayCommand]
    private void Done() => _written.TrySetResult();
}

/// <summary>Another player has our name there.</summary>
internal sealed partial class NameStep(JoinTarget target, ProfileName taken, Action<JoinTarget> join, ICommand back) : JoinStep("Choose another name", back)
{
    public string Text { get; } = $"Another player on {target.Name} is called {taken}. The name that you choose here is only for this server, and your profile keeps its own.";

    [ObservableProperty]
    [NotifyCanExecuteChangedFor(nameof(JoinCommand))]
    public partial string Name { get; set; } = Next(taken).Value;

    [ObservableProperty]
    public partial string? Problem { get; private set; }

    [RelayCommand(CanExecute = nameof(CanJoin))]
    private void Join()
    {
        if (ProfileName.TryCreate(Name, out var name))
        {
            join(target with { As = name });
        }
        else
        {
            Problem = $"This name does not work. Take up to {ProfileName.MaxLength} letters, digits, spaces, - or _.";
        }
    }

    private bool CanJoin() => !string.IsNullOrWhiteSpace(Name);

    /// <summary>"Ana" becomes "Ana-2", and that becomes "Ana-3".</summary>
    private static ProfileName Next(ProfileName taken) =>
        taken.Value.LastIndexOf('-') is > 0 and var dash && int.TryParse(taken.Value.AsSpan(dash + 1), NumberStyles.None, CultureInfo.InvariantCulture, out var number) && number < 1000
            && ProfileName.TryCreate(taken.Value[..dash], out var name) ? name.WithNumber(number + 1) : taken.WithNumber(2);
}

/// <summary>The server has another key than at the first visit. Two clicks, because it may be somebody else's.</summary>
internal sealed partial class NewKeyStep(JoinTarget target, Action<JoinTarget> join, ICommand back) : JoinStep("This server has changed", back)
{
    public string Text { get; } = $"{target.Name} has another key than at your first visit. Either its admin has set it up anew, or another computer is posing as this server.";

    [ObservableProperty]
    [NotifyCanExecuteChangedFor(nameof(TrustCommand))]
    public partial bool HasAsked { get; set; }

    [RelayCommand(CanExecute = nameof(HasAsked))]
    private void Trust() => join(target with { TrustsNewKey = true });
}

/// <summary>Gets an account back whose key is lost.</summary>
/// <param name="target">With the code if one was tried: a wrong letter is easier to mend than all to type.</param>
internal sealed partial class LostAccountStep(JoinTarget target, string? problem, Action<JoinTarget> join, ICommand back) : JoinStep("Get your account back", back)
{
    public string Text { get; } = $"Type the recovery code that Phylum showed you at your first visit to {target.Name}. The account then belongs to the profile that you are using now.";

    [ObservableProperty]
    [NotifyCanExecuteChangedFor(nameof(JoinCommand))]
    public partial string Code { get; set; } = target.Recovery?.ToCode() ?? "";

    [ObservableProperty]
    public partial string? Problem { get; private set; } = problem;

    [RelayCommand(CanExecute = nameof(CanJoin))]
    private void Join()
    {
        if (RecoveryCode.TryRead(Code, out var code))
        {
            join(target with { Recovery = code });
        }
        else
        {
            Problem = "This is not a whole recovery code. Compare it with what you wrote down, letter by letter.";
        }
    }

    private bool CanJoin() => !string.IsNullOrWhiteSpace(Code);
}
