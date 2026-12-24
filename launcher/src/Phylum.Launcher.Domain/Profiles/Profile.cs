namespace Phylum.Launcher.Domain.Profiles;

/// <summary>A player on this computer: who they are, and which of the server's saves is theirs.</summary>
public sealed record Profile(ProfileId Id, ProfileName Name, ProfileKey Key, SaveKey Save)
{
    public static Profile Create(ProfileName name)
    {
        var id = ProfileId.New();
        return new Profile(id, name, ProfileKey.New(), SaveKey.For(id));
    }

    /// <summary>A profile for progress that has none: from before the launcher, or left by an interrupted import.</summary>
    public static Profile Adopt(ProfileName name, SaveKey save) => new(save.Owner ?? ProfileId.New(), name, ProfileKey.New(), save);
}
