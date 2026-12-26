namespace Phylum.Launcher.Infrastructure.Files;

internal static class RealPath
{
    /// <summary>The same place without links on the way. .NET itself follows only a link at the end.</summary>
    public static string Of(string path)
    {
        var full = Path.GetFullPath(path);
        var real = Path.GetPathRoot(full)!;
        foreach (var part in full[real.Length..].Split(Path.DirectorySeparatorChar, StringSplitOptions.RemoveEmptyEntries))
        {
            real = Path.Combine(real, part);
            if (TargetOf(real) is { } target)
            {
                real = Of(target);  // Which may go through further links
            }
        }
        return real;
    }

    private static string? TargetOf(string path)
    {
        try
        {
            return Directory.ResolveLinkTarget(path, returnFinalTarget: false)?.FullName;
        }
        catch (Exception fault) when (fault is IOException or UnauthorizedAccessException)
        {
            return null;  // Not there, or not ours to look at
        }
    }
}
