namespace Phylum.Launcher.Infrastructure.Playing;

/// <summary>Two servers on the same saves would overwrite each other's progress, and so would a server and a visit to a friend.</summary>
internal sealed class SavesLock(LauncherFolders folders)
{
    /// <returns>To be disposed of when the saves are free again, at the latest it ends with the launcher. Null if somebody has it.</returns>
    public IDisposable? TryTake()
    {
        Directory.CreateDirectory(folders.Saves);  // The server cannot make a new account without it
        try
        {
            return new FileStream(Path.Combine(folders.Server, "playing.lock"), FileMode.OpenOrCreate, FileAccess.ReadWrite, FileShare.None);
        }
        catch (IOException)
        {
            return null;
        }
    }
}
