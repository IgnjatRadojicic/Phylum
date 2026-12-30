using Phylum.Launcher.Application.Common;
using Phylum.Launcher.Domain.Campaign;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Application.Profiles;

/// <summary>Everything a player can do with profiles. Each call loads, changes and stores the roster.</summary>
public sealed class ProfileService(IProfileStore profiles, ISaveStore saves, IProfileFile file, INameSuggester names)
{
    public Task<ProfileRoster> GetAsync(CancellationToken cancellation = default) => profiles.LoadAsync(cancellation);

    /// <summary>How far each save has come. Profiles that were never played are not in it.</summary>
    public async Task<IReadOnlyDictionary<SaveKey, CampaignProgress>> GetProgressAsync(CancellationToken cancellation = default) =>
        (await saves.ListAsync(cancellation)).ToDictionary(s => s.Key, s => s.Progress);

    public async Task<ProfileName> SuggestNameAsync(CancellationToken cancellation = default) =>
        (await profiles.LoadAsync(cancellation)).FreeName(names.Suggest());

    /// <summary>Makes a new profile and puts it in use.</summary>
    public async Task<Result<Profile, ProfileError>> CreateAsync(string? name, CancellationToken cancellation = default)
    {
        if (!ProfileName.TryCreate(name, out var valid))
        {
            return ProfileError.InvalidName;
        }
        var roster = await profiles.LoadAsync(cancellation);
        if (roster.IsTaken(valid))
        {
            return ProfileError.NameTaken;
        }
        var profile = Profile.Create(valid);
        roster.Add(profile);
        roster.Use(profile.Id);
        await profiles.SaveAsync(roster, cancellation);
        return profile;
    }

    public async Task<Result<Profile, ProfileError>> RenameAsync(ProfileId id, string? name, CancellationToken cancellation = default)
    {
        if (!ProfileName.TryCreate(name, out var valid))
        {
            return ProfileError.InvalidName;
        }
        var roster = await profiles.LoadAsync(cancellation);
        if (roster.Find(id) is not { } profile)
        {
            return ProfileError.NotFound;
        }
        if (roster.IsTaken(valid) && !profile.Name.Equals(valid))
        {
            return ProfileError.NameTaken;
        }
        var renamed = roster.Rename(id, valid);
        await profiles.SaveAsync(roster, cancellation);
        return renamed;
    }

    /// <param name="picture">Null to go back to none.</param>
    public async Task<Result<Profile, ProfileError>> ChoosePictureAsync(ProfileId id, ProfilePicture? picture, CancellationToken cancellation = default)
    {
        var roster = await profiles.LoadAsync(cancellation);
        if (roster.Find(id) is null)
        {
            return ProfileError.NotFound;
        }
        var profile = roster.ChoosePicture(id, picture);
        await profiles.SaveAsync(roster, cancellation);
        return profile;
    }

    public async Task<Result<Profile, ProfileError>> UseAsync(ProfileId id, CancellationToken cancellation = default)
    {
        var roster = await profiles.LoadAsync(cancellation);
        if (roster.Find(id) is null)
        {
            return ProfileError.NotFound;
        }
        var profile = roster.Use(id);
        await profiles.SaveAsync(roster, cancellation);
        return profile;
    }

    /// <summary>Removes the profile and its progress for good.</summary>
    public async Task<Result<Profile, ProfileError>> DeleteAsync(ProfileId id, CancellationToken cancellation = default)
    {
        using var hold = await saves.HoldAsync(cancellation);
        if (hold is null)
        {
            return ProfileError.InUse;
        }
        var roster = await profiles.LoadAsync(cancellation);
        if (roster.Find(id) is not { } profile)
        {
            return ProfileError.NotFound;
        }
        roster.Remove(id);
        await profiles.SaveAsync(roster, cancellation);
        // The progress last: if this fails, the save gets a profile again (AdoptSavesAsync) and nothing is half gone
        await saves.DeleteAsync(profile.Save, cancellation);
        return profile;
    }

    /// <summary>Writes the profile with its private key and progress. Whoever can open this file can play as this profile.</summary>
    public async Task<Result<Profile, ProfileError>> ExportAsync(ProfileId id, Stream target, string? password = null, CancellationToken cancellation = default)
    {
        var roster = await profiles.LoadAsync(cancellation);
        if (roster.Find(id) is not { } profile)
        {
            return ProfileError.NotFound;
        }
        var progress = await saves.ReadAsync(profile.Save, cancellation);
        var looks = progress is null ? null : await saves.ReadLooksAsync(progress, cancellation);
        await file.WriteAsync(target, new ExportedProfile(profile.Id, profile.Name, profile.Key, progress, profile.Picture, looks), password, cancellation);
        return profile;
    }

    /// <summary>Adds a profile from another computer. It never replaces one that is here, nor its progress.</summary>
    public async Task<Result<Profile, ProfileError>> ImportAsync(Stream source, string? password = null, CancellationToken cancellation = default)
    {
        var read = await file.ReadAsync(source, password, cancellation);
        if (!read.IsSuccess)
        {
            return read.Error.Value;
        }
        var exported = read.Value;
        var roster = await profiles.LoadAsync(cancellation);
        var save = SaveKey.For(exported.Id);
        if (roster.Find(exported.Id) is not null || roster.HasSave(save))
        {
            return ProfileError.AlreadyHere;
        }
        var profile = new Profile(exported.Id, roster.FreeName(exported.Name), exported.Key, save, exported.Picture);
        await AddAsync(roster, profile, exported.Progress, exported.Looks ?? [], cancellation);
        return profile;
    }

    /// <summary>Makes a new profile of one from Darkspin. That one stays as it is, and the two know nothing of each other afterwards.</summary>
    public async Task<Profile> AddAsync(DarkspinProfile found, CancellationToken cancellation = default)
    {
        var roster = await profiles.LoadAsync(cancellation);
        var name = ProfileName.TryCreate(found.Name, out var valid) ? valid : names.Suggest();
        var profile = Profile.Create(roster.FreeName(name)) with { Picture = found.Picture };
        await AddAsync(roster, profile, found.Progress, found.Looks, cancellation);
        return profile;
    }

    private async Task AddAsync(ProfileRoster roster, Profile profile, byte[]? progress, IReadOnlyList<HeroLook> looks, CancellationToken cancellation)
    {
        roster.Add(profile);
        // The progress first: if storing the roster then fails, the save still finds its way back (AdoptSavesAsync)
        if (progress is not null)
        {
            await saves.KeepCopyAsync(profile.Save, cancellation);  // There can be one that has lost its profile
            await saves.WriteAsync(profile.Save, await saves.TakeLooksAsync(progress, looks, cancellation), cancellation);
        }
        await profiles.SaveAsync(roster, cancellation);
    }

    /// <summary>Gives every save without a profile one, and returns the new ones.</summary>
    public async Task<IReadOnlyList<Profile>> AdoptSavesAsync(CancellationToken cancellation = default)
    {
        var roster = await profiles.LoadAsync(cancellation);
        var adopted = new List<Profile>();
        foreach (var save in await saves.ListAsync(cancellation))
        {
            if (roster.HasSave(save.Key) || save.Key.IsFriends)
            {
                continue;
            }
            var name = ProfileName.TryCreate(save.PlayerName, out var valid) ? valid : names.Suggest();
            var profile = Profile.Adopt(roster.FreeName(name), save.Key, save.Picture);
            roster.Add(profile);
            adopted.Add(profile);
        }
        if (adopted.Count > 0)
        {
            await profiles.SaveAsync(roster, cancellation);
        }
        return adopted;
    }
}
