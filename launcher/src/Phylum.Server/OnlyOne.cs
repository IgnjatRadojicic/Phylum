namespace Phylum.Server;

/// <summary>
/// A second server on the same folder would take the first one's orders and fleets away and could write over its players' progress. Somebody
/// only has to type <c>phylum-server run</c> while the service runs. The system frees the file when the program ends, however that happens.
/// </summary>
internal static class OnlyOne
{
    /// <returns>To be held until the end. Null if another one runs here.</returns>
    /// <exception cref="UnauthorizedAccessException">The folder belongs to another user.</exception>
    public static IDisposable? TryBegin(string folder)
    {
        Directory.CreateDirectory(folder);
        try
        {
            // For this user alone: whoever can open it can hold it, and then no server could start any more
            return new FileStream(Path.Combine(folder, "running.lock"), new FileStreamOptions
            {
                Mode = FileMode.OpenOrCreate, Access = FileAccess.ReadWrite, Share = FileShare.None, UnixCreateMode = UnixFileMode.UserRead | UnixFileMode.UserWrite,
            });
        }
        catch (IOException)
        {
            return null;
        }
    }
}
