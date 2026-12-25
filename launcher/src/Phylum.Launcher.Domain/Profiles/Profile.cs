namespace Phylum.Launcher.Domain.Profiles;

/// <summary>A player on this computer: who they are, and which of the server's saves is theirs.</summary>
/// <param name="Picture">Null until the player chooses one. The launcher then shows a cell instead, and the game its picture 0.</param>
public sealed record Profile(ProfileId Id, ProfileName Name, ProfileKey Key, SaveKey Save, ProfilePicture? Picture = null)
{
    public static Profile Create(ProfileName name)
    {
        var id = ProfileId.New();
        return new Profile(id, name, ProfileKey.New(), SaveKey.For(id));
    }

    /// <summary>A profile for progress that has none: from before the launcher, or left by an interrupted import.</summary>
    public static Profile Adopt(ProfileName name, SaveKey save, ProfilePicture? picture = null) =>
        new(save.Owner ?? ProfileId.New(), name, ProfileKey.New(), save, picture);
}
