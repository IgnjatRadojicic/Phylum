namespace Phylum.Launcher.Domain.Profiles;

/// <summary>
/// All profiles on this computer and the one in use. No two share an id, a name or a save, and one is in use whenever
/// there are any.
/// </summary>
public sealed class ProfileRoster
{
    private readonly List<Profile> _profiles = [];

    public ProfileRoster()
    {
    }

    /// <summary>Rebuilds a stored roster. If the one in use is no longer there, the first one is.</summary>
    public ProfileRoster(IEnumerable<Profile> profiles, ProfileId? current)
    {
        foreach (var profile in profiles)
        {
            Add(profile);
        }
        Current = _profiles.Find(p => p.Id == current) ?? _profiles.FirstOrDefault();
    }

    public IReadOnlyList<Profile> Profiles => _profiles;

    public Profile? Current { get; private set; }

    public Profile? Find(ProfileId id) => _profiles.Find(p => p.Id == id);

    public bool IsTaken(ProfileName name) => _profiles.Exists(p => p.Name.Equals(name));

    public bool HasSave(SaveKey save) => _profiles.Exists(p => p.Save == save);

    /// <summary>The name itself, or the first numbered one that is free.</summary>
    public ProfileName FreeName(ProfileName wanted)
    {
        var name = wanted;
        for (var number = 2; IsTaken(name); number++)
        {
            name = wanted.WithNumber(number);
        }
        return name;
    }

    public void Add(Profile profile)
    {
        if (Find(profile.Id) is not null || IsTaken(profile.Name) || HasSave(profile.Save))
        {
            throw new InvalidOperationException($"Profile '{profile.Name}' has an id, name or save that is in use.");
        }
        _profiles.Add(profile);
        Current ??= profile;
    }

    public Profile Rename(ProfileId id, ProfileName name)
    {
        if (_profiles.Exists(p => p.Id != id && p.Name.Equals(name)))
        {
            throw new InvalidOperationException($"The name '{name}' is in use.");
        }
        return Change(id, profile => profile with { Name = name });
    }

    public Profile ChoosePicture(ProfileId id, ProfilePicture? picture) => Change(id, profile => profile with { Picture = picture });

    /// <summary>If it was the one in use, the first of the others is.</summary>
    public void Remove(ProfileId id)
    {
        _profiles.RemoveAt(IndexOf(id));
        if (Current?.Id == id)
        {
            Current = _profiles.FirstOrDefault();
        }
    }

    public Profile Use(ProfileId id) => Current = _profiles[IndexOf(id)];

    private Profile Change(ProfileId id, Func<Profile, Profile> change)
    {
        var index = IndexOf(id);
        var changed = change(_profiles[index]);
        _profiles[index] = changed;
        if (Current?.Id == id)
        {
            Current = changed;
        }
        return changed;
    }

    private int IndexOf(ProfileId id)
    {
        var index = _profiles.FindIndex(p => p.Id == id);
        return index >= 0 ? index : throw new InvalidOperationException($"There is no profile {id}.");
    }
}
