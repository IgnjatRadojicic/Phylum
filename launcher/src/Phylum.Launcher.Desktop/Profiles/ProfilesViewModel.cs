using System.Collections.ObjectModel;
using CommunityToolkit.Mvvm.ComponentModel;
using CommunityToolkit.Mvvm.Input;
using Phylum.Launcher.Application.Common;
using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Desktop.Services;
using Phylum.Launcher.Desktop.Shell;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Desktop.Profiles;

internal sealed partial class ProfilesViewModel(ProfileService service, IFilePicker files) : ObservableObject, IPage
{
    public string Title => "Profiles";

    public ObservableCollection<ProfileItemViewModel> Items { get; } = [];

    [ObservableProperty]
    public partial ProfileItemViewModel? Current { get; private set; }

    /// <summary>What came of the last thing the player did here.</summary>
    [ObservableProperty]
    public partial string? Message { get; private set; }

    [ObservableProperty]
    public partial bool IsProblem { get; private set; }

    [ObservableProperty]
    public partial bool IsCreating { get; set; }

    [ObservableProperty]
    public partial string NewName { get; set; } = "";

    /// <summary>On the first start there is a profile right away: one for each older save, or a new one.</summary>
    public async Task LoadAsync()
    {
        await service.AdoptSavesAsync();
        if ((await service.GetAsync()).Current is null)
        {
            await service.CreateAsync((await service.SuggestNameAsync()).Value);
        }
        await RefreshAsync();
    }

    public async Task UseAsync(ProfileId id) => await ShowAsync(await service.UseAsync(id), p => $"{p.Name} is in use now.");

    public async Task RenameAsync(ProfileId id, string name) => await ShowAsync(await service.RenameAsync(id, name), p => $"Renamed to {p.Name}.");

    public async Task ExportAsync(ProfileId id, string name)
    {
        await using var target = await files.SaveProfileAsync(name);
        if (target is not null)
        {
            await ShowAsync(await service.ExportAsync(id, target), p => $"{p.Name} is exported. Whoever has the file can play as this profile.");
        }
    }

    [RelayCommand]
    private async Task StartCreate() => (NewName, IsCreating) = ((await service.SuggestNameAsync()).Value, true);

    [RelayCommand]
    private void CancelCreate() => IsCreating = false;

    [RelayCommand]
    private async Task Create()
    {
        var result = await service.CreateAsync(NewName);
        IsCreating = !result.IsSuccess;
        await ShowAsync(result, p => $"{p.Name} is ready and in use.");
    }

    [RelayCommand]
    private async Task Import()
    {
        await using var source = await files.OpenProfileAsync();
        if (source is not null)
        {
            await ShowAsync(await service.ImportAsync(source), p => $"{p.Name} is imported.");
        }
    }

    private async Task ShowAsync(Result<Profile, ProfileError> result, Func<Profile, string> success)
    {
        IsProblem = !result.IsSuccess;
        Message = result.IsSuccess ? success(result.Value) : Explain(result.Error.Value);
        if (result.IsSuccess)
        {
            await RefreshAsync();
        }
    }

    /// <summary>Reads everything again, such as the progress after a game.</summary>
    public async Task RefreshAsync()
    {
        var roster = await service.GetAsync();
        var progress = await service.GetProgressAsync();
        Items.Clear();
        foreach (var profile in roster.Profiles)
        {
            Items.Add(new ProfileItemViewModel(profile, progress.GetValueOrDefault(profile.Save), profile == roster.Current, this));
        }
        Current = Items.FirstOrDefault(i => i.IsCurrent);
    }

    private static string Explain(ProfileError error) => error switch
    {
        ProfileError.InvalidName => $"A name has 1 to {ProfileName.MaxLength} letters, digits, single spaces, '-' or '_'.",
        ProfileError.NameTaken => "Another profile has this name.",
        ProfileError.NotFound => "This profile is no longer there.",
        ProfileError.AlreadyHere => "This profile is already on this computer. Nothing was changed.",
        ProfileError.UnreadableFile => "This is not a Phylum profile, or the file is damaged.",
        _ => throw new ArgumentOutOfRangeException(nameof(error), error, null),
    };
}
