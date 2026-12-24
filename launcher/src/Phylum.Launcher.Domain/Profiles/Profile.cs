namespace Phylum.Launcher.Domain.Profiles;

/// <summary>A player on this computer: who they are, and which of the server's saves is theirs.</summary>
public sealed record Profile(ProfileId Id, ProfileName Name, ProfileKey Key, SaveKey Save)
{
    public static Profile Create(ProfileName name)
    {
        var id = ProfileId.New();
        return new Profile(id, name, ProfileKey.New(), SaveKey.For(id));
    }

    /// <summary>A profile for progress that was there before the launcher.</summary>
    public static Profile Adopt(ProfileName name, SaveKey save) => new(ProfileId.New(), name, ProfileKey.New(), save);
}
