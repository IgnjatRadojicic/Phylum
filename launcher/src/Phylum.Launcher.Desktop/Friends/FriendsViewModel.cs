using System.Collections.ObjectModel;
using Avalonia.Threading;
using CommunityToolkit.Mvvm.ComponentModel;
using CommunityToolkit.Mvvm.Input;
using Phylum.Launcher.Application.Friends;
using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Desktop.Multiplayer;
using Phylum.Launcher.Desktop.Profiles;
using Phylum.Launcher.Desktop.Shell;
using Phylum.Launcher.Domain.Friends;

namespace Phylum.Launcher.Desktop.Friends;

/// <summary>The friends of the profile in use, the way to a new one, and the player's own server for them.</summary>
internal sealed partial class FriendsViewModel : ObservableObject, IPage
{
    private static readonly TimeSpan LookEvery = TimeSpan.FromSeconds(30);

    private readonly FriendService _friends;
    private readonly IFriendVisit _visits;
    private readonly ProfileService _profileService;
    private readonly ProfilesViewModel _profiles;
    private readonly DispatcherTimer _timer;

    public FriendsViewModel(HostViewModel host, JoinViewModel join, FriendService friends, IFriendVisit visits, ProfileService profileService, ProfilesViewModel profiles)
    {
        (Host, Join, _friends, _visits, _profileService, _profiles) = (host, join, friends, visits, profileService, profiles);
        _timer = new DispatcherTimer(LookEvery, DispatcherPriority.Background, (_, _) => LookCommand.Execute(null));
        _timer.Stop();
        friends.Changed += () => Dispatcher.UIThread.Post(() => LoadCommand.Execute(null));
        profiles.PropertyChanged += (_, change) =>
        {
            if (change.PropertyName is nameof(ProfilesViewModel.Current) or nameof(ProfilesViewModel.Pictures))
            {
                LoadCommand.Execute(null);
            }
        };
        join.PropertyChanged += (_, change) =>
        {
            if (change.PropertyName is nameof(JoinViewModel.Notice) or nameof(JoinViewModel.Target))
            {
                OnPropertyChanged(nameof(HasNotice));
            }
            if (change.PropertyName == nameof(JoinViewModel.IsIn) && join.IsIn || change.PropertyName == nameof(JoinViewModel.Target) && join.Target.IsServer)
            {
                IsAdding = false;  // The code has done its work, or was a server's, which goes on under Multiplayer
            }
        };
    }

    public string Title => "Friends";

    /// <summary>What is said about a server stands under Multiplayer.</summary>
    public bool HasNotice => Join.Notice is not null && !Join.Target.IsServer;

    public HostViewModel Host { get; }

    public JoinViewModel Join { get; }

    public ObservableCollection<FriendViewModel> Items { get; } = [];

    /// <summary>Whether the player's own server is shown instead of the list.</summary>
    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(IsList))]
    public partial bool IsHosting { get; private set; }

    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(IsList))]
    public partial bool IsAdding { get; private set; }

    public bool IsList => !IsHosting && !IsAdding;

    /// <summary>We look for their servers only while the player looks at the list.</summary>
    public void Show(bool isShown)
    {
        _timer.IsEnabled = isShown;
        if (isShown)
        {
            LookCommand.Execute(null);
        }
    }

    [RelayCommand]
    public async Task OpenHostAsync()
    {
        await Host.LoadAsync();
        (IsHosting, IsAdding) = (true, false);
    }

    [RelayCommand]
    private void CloseHost() => IsHosting = false;

    [RelayCommand]
    private void StartAdd() => IsAdding = true;

    [RelayCommand]
    private void CancelAdd()
    {
        IsAdding = false;
        if (Join.CanGiveUp)
        {
            Join.JoinCancelCommand.Execute(null);
        }
    }

    [RelayCommand(AllowConcurrentExecutions = true)]
    private async Task LoadAsync()
    {
        IReadOnlyList<FriendEntry> friends = (await _profileService.GetAsync()).Current is { } me ? await _friends.GetAsync(me.Id) : [];
        var known = Items.ToDictionary(item => item.Friend.Key, item => item.IsOpen);
        Items.Clear();
        foreach (var friend in friends.OrderBy(friend => friend.Name.Value, StringComparer.OrdinalIgnoreCase))
        {
            Items.Add(new FriendViewModel(friend, _profiles.ImageOf(friend.Picture), Join, RemoveAsync) { IsOpen = known.GetValueOrDefault(friend.Key) });
        }
        if (_timer.IsEnabled)
        {
            LookCommand.Execute(null);
        }
    }

    [RelayCommand]
    private async Task LookAsync()
    {
        // During a visit there is nowhere else to go, and one of them would get the calls beside our game
        if (Join.JoinCommand.IsRunning || (await _profileService.GetAsync()).Current is not { } me)
        {
            return;
        }
        await Task.WhenAll(Items.ToList().Select(async item => item.IsOpen = await Task.Run(() => _visits.IsOpenAsync(me, item.Friend, CancellationToken.None))));
    }

    /// <summary>If they are on our server right now, they go home as well.</summary>
    private async Task RemoveAsync(FriendEntry friend)
    {
        if ((await _profileService.GetAsync()).Current is { } me)
        {
            await _friends.RemoveAsync(me.Id, friend.Key);
            await Host.Door.SendHomeAsync(friend.Key);
        }
    }
}
