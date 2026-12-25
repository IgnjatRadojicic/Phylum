namespace Phylum.Launcher.Infrastructure.Playing;

internal static class FolderCopy
{
    /// <summary>Copies what is missing or different. What else is in the target stays.</summary>
    public static void Update(string source, string target)
    {
        foreach (var file in new DirectoryInfo(source).EnumerateFiles("*", SearchOption.AllDirectories))
        {
            var copy = new FileInfo(Path.Combine(target, Path.GetRelativePath(source, file.FullName)));
            if (!copy.Exists || copy.Length != file.Length || copy.LastWriteTimeUtc != file.LastWriteTimeUtc)
            {
                copy.Directory!.Create();
                file.CopyTo(copy.FullName, overwrite: true);  // Keeps the time, so the next start finds them equal
            }
        }
    }
}
