namespace Phylum.Launcher.Application.Profiles;

public enum ProfileError
{
    InvalidName,
    NameTaken,
    NotFound,

    /// <summary>The profile to import is on this computer already. Its progress is left alone.</summary>
    AlreadyHere,

    /// <summary>A game, a visit or an open server uses the progress, and would write it back.</summary>
    InUse,

    UnreadableFile,

    /// <summary>The file has a password, and none was given.</summary>
    PasswordNeeded,

    /// <summary>The password is wrong, or the file was changed after it was made.</summary>
    WrongPassword,

    /// <summary>Its file is damaged, or it was just being written.</summary>
    DarkspinUnreadable,

    /// <summary>The file is whole, but from a version of Darkspin that keeps it in another way.</summary>
    DarkspinUnknown,
}
