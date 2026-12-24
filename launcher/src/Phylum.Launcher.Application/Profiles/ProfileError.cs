namespace Phylum.Launcher.Application.Profiles;

public enum ProfileError
{
    InvalidName,
    NameTaken,
    NotFound,

    /// <summary>The profile to import is on this computer already. Its progress is left alone.</summary>
    AlreadyHere,

    UnreadableFile,
}
