using System.Collections.ObjectModel;
using Avalonia.Media.Imaging;
using CommunityToolkit.Mvvm.ComponentModel;
using CommunityToolkit.Mvvm.Input;
using Phylum.Launcher.Application.Common;
using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Desktop.Services;
using Phylum.Launcher.Desktop.Shell;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Desktop.Profiles;

internal sealed partial class ProfilesViewModel(ProfileService service, RestoreService restores, IPlayerPictures pictures, IDarkspinSaves darkspin, IFilePicker files) : ObservableObject, IPage
{
    public string Title => "Profiles";

    /// <summary>The file that waits for its password.</summary>
    private Stream? _toImport;

    public ObservableCollection<ProfileItemViewModel> Items { get; } = [];

    /// <summary>All pictures of the game. Empty until the setup has taken them out of it.</summary>
    [ObservableProperty]
    public partial IReadOnlyList<PictureChoice> Pictures { get; private set; } = [];

    [ObservableProperty]
    public partial ProfileItemViewModel? Current { get; private set; }

    /// <summary>While the game runs, the server would write the progress of a deleted profile back.</summary>
    [ObservableProperty]
    public partial bool IsLocked { get; set; }

    /// <summary>What came of the last thing the player did here.</summary>
    [ObservableProperty]
    public partial string? Message { get; private set; }

    [ObservableProperty]
    public partial bool IsProblem { get; private set; }

    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(IsIdle))]
    public partial bool IsCreating { get; set; }

    /// <summary>Asking for the password of a file to import.</summary>
    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(IsIdle))]
    public partial bool IsUnlocking { get; private set; }

    [ObservableProperty]
    public partial string ImportPassword { get; set; } = "";

    /// <summary>Whether this computer has profiles of Darkspin. Without any, nothing here mentions it.</summary>
    [ObservableProperty]
    public partial bool HasDarkspin { get; private set; }

    /// <summary>Its profiles, while the player chooses from them. Null otherwise.</summary>
    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(IsIdle))]
    public partial IReadOnlyList<DarkspinItem>? FromDarkspin { get; private set; }

    public bool IsIdle => !IsCreating && !IsUnlocking && FromDarkspin is null;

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

    public async Task ChoosePictureAsync(ProfileId id, ProfilePicture? picture) =>
        await ShowAsync(await service.ChoosePictureAsync(id, picture), p => $"{p.Name} has a new picture. The game shows it from its next start.");

    /// <summary>Takes the pictures that the setup has written. Leaves alone what the player is typing.</summary>
    [RelayCommand]
    public async Task LoadPicturesAsync()
    {
        var found = await pictures.ReadAsync(CancellationToken.None);
        Pictures = [.. found.OrderBy(p => p.Key.Number).Select(p => new PictureChoice(p.Key, new Bitmap(new MemoryStream(p.Value))))];
        foreach (var item in Items)
        {
            item.Image = ImageOf(item.Picture);
        }
    }

    /// <summary>Puts an earlier progress in the place of the one now, of which a copy is kept.</summary>
    /// <returns>What is in the way, or null.</returns>
    public async Task<string?> RestoreAsync(Profile profile, SaveBackup backup)
    {
        var error = await restores.RestoreAsync(profile, backup);
        var problem = error is { } reason ? Explain(reason) : null;
        IsProblem = problem is not null;
        Message = problem ?? $"{profile.Name} is back at {SaveTexts.TimeOf(backup)}. The progress from before that can be restored as well.";
        await RefreshAsync();
        return problem;
    }

    public async Task RenameAsync(ProfileId id, string name) => await ShowAsync(await service.RenameAsync(id, name), p => $"Renamed to {p.Name}.");

    /// <returns>Whether a file was written.</returns>
    public async Task<bool> ExportAsync(ProfileId id, string name, string password)
    {
        // The whole content first: opening an older file to write over it empties it at once
        using var content = new MemoryStream();
        // Making the password hard to guess takes a moment of work, so not on this thread
        var result = await Task.Run(() => service.ExportAsync(id, content, password));
        if (result.IsSuccess)
        {
            await using var target = await files.SaveProfileAsync(name);
            if (target is null)
            {
                return false;
            }
            content.Position = 0;
            await content.CopyToAsync(target);
        }
        await ShowAsync(result, p => password.Length > 0
            ? $"{p.Name} is exported. The file opens with your password only, and nobody can recover it."
            : $"{p.Name} is exported. Whoever has the file can play as this profile.");
        return result.IsSuccess;
    }

    public async Task DeleteAsync(ProfileId id)
    {
        await ShowAsync(await service.DeleteAsync(id), p => $"{p.Name} is deleted.");
        if (Current is null)
        {
            await LoadAsync();  // It was the last one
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
        if (await files.OpenProfileAsync() is { } source)
        {
            _toImport = source;
            await ContinueImport();
        }
    }

    /// <summary>Tries again with the password, once the player has typed one.</summary>
    [RelayCommand]
    private async Task ContinueImport()
    {
        if (_toImport is not { } source)
        {
            return;
        }
        source.Position = 0;
        var password = ImportPassword;
        var result = await Task.Run(() => service.ImportAsync(source, password));
        if (result.Error is ProfileError.PasswordNeeded or ProfileError.WrongPassword)
        {
            IsUnlocking = true;
        }
        else
        {
            await CancelImport();
        }
        await ShowAsync(result, p => $"{p.Name} is imported.");
    }

    [RelayCommand]
    private async Task CancelImport()
    {
        (ImportPassword, IsUnlocking, Message) = ("", false, null);
        if (_toImport is { } source)
        {
            _toImport = null;
            await source.DisposeAsync();
        }
    }

    /// <summary>Once the game is found: that is where Darkspin keeps them.</summary>
    [RelayCommand]
    private async Task LookForDarkspin() => HasDarkspin = await darkspin.AreThereAsync(CancellationToken.None);

    [RelayCommand]
    private async Task OpenDarkspin()
    {
        var found = await darkspin.ReadAsync(CancellationToken.None);
        IsProblem = !found.IsSuccess;
        Message = found switch
        {
            { Error: { } error } => Explain(error),
            { Value.Length: 0 } => "No profile in Darkspin has finished the tutorial yet, so there is nothing to import.",
            _ => null,
        };
        FromDarkspin = found.Value is { Length: > 0 } profiles
            ? [.. profiles.Select(profile => new DarkspinItem(profile.Name, SaveTexts.Of(profile.Contents), ImageOf(profile.Picture ?? ProfilePicture.All[0]), new AsyncRelayCommand(() => TakeAsync(profile))))]
            : null;
    }

    [RelayCommand]
    private void CloseDarkspin() => FromDarkspin = null;

    private async Task TakeAsync(DarkspinProfile found)
    {
        FromDarkspin = null;
        await ShowAsync(await service.AddAsync(found), p => $"{p.Name} is imported. Your profile in Darkspin stays as it is.");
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
        var backups = new Dictionary<ProfileId, IReadOnlyList<SaveBackup>>();
        foreach (var profile in roster.Profiles)
        {
            backups[profile.Id] = await restores.ListAsync(profile);
        }
        Items.Clear();  // After all that waiting: two refreshes at once would otherwise show everything twice
        foreach (var profile in roster.Profiles)
        {
            Items.Add(new ProfileItemViewModel(profile, progress.GetValueOrDefault(profile.Save), profile == roster.Current, this)
            {
                Image = ImageOf(profile.Picture),
                Backups = [.. backups[profile.Id].Select(backup => new BackupViewModel(backup, () => RestoreAsync(profile, backup)))],
            });
        }
        Current = Items.FirstOrDefault(i => i.IsCurrent);
    }

    public Bitmap? ImageOf(ProfilePicture? picture) => Pictures.FirstOrDefault(choice => choice.Picture == picture)?.Image;

    private static string Explain(RestoreError error) => error switch
    {
        RestoreError.AlreadyPlaying => "Nothing can be restored while the game runs or your server is open. Close it first.",
        RestoreError.NotThere => "This copy is no longer there.",
        _ => throw new ArgumentOutOfRangeException(nameof(error), error, null),
    };

    private static string Explain(ProfileError error) => error switch
    {
        ProfileError.InvalidName => $"A name has 1 to {ProfileName.MaxLength} letters, digits, single spaces, '-' or '_'.",
        ProfileError.NameTaken => "Another profile has this name.",
        ProfileError.NotFound => "This profile is no longer there.",
        ProfileError.AlreadyHere => "This profile is already on this computer. Nothing was changed.",
        ProfileError.InUse => "A profile cannot be deleted while the game runs or your server is open. Close it first.",
        ProfileError.UnreadableFile => "This is not a Phylum profile, or the file is damaged.",
        ProfileError.PasswordNeeded => "This file has a password.",
        ProfileError.DarkspinUnreadable => "Darkspin's saves could not be read. Close Darkspin and the game, then try again.",
        ProfileError.DarkspinUnknown => "This version of Darkspin saves in a way that Phylum does not know yet. Nothing was imported.",
        ProfileError.WrongPassword => "The password is wrong, or the file is damaged.",
        _ => throw new ArgumentOutOfRangeException(nameof(error), error, null),
    };
}
