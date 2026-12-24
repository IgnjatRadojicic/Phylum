namespace Phylum.Launcher.Application.Profiles;

public enum ProfileError
{
    InvalidName,
    NameTaken,
    NotFound,

    /// <summary>The profile to import is on this computer already. Its progress is left alone.</summary>
    AlreadyHere,

    UnreadableFile,

    /// <summary>The file has a password, and none was given.</summary>
    PasswordNeeded,

    /// <summary>The password is wrong, or the file was changed after it was made.</summary>
    WrongPassword,
}
