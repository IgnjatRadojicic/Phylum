namespace Phylum.Fleets;

/// <summary>One folder made of several that cannot be changed: links to what is in them.</summary>
internal static class LinkedFolder
{
    /// <summary>A folder that is in more than one of them is made here, with what each has in it. Of a file that is there twice, the first counts.</summary>
    public static void Make(string place, params IReadOnlyList<string> sources)
    {
        Directory.CreateDirectory(place);
        foreach (var name in sources.Where(Directory.Exists).SelectMany(Directory.EnumerateFileSystemEntries).Select(path => Path.GetFileName(path)).Distinct(StringComparer.Ordinal).ToList())
        {
            var (link, found) = (Path.Combine(place, name), sources.Select(source => Path.Combine(source, name)).Where(Path.Exists).ToList());
            if (found.Count > 1 && found.TrueForAll(Directory.Exists))
            {
                Make(link, found);
            }
            else if (!Path.Exists(link))
            {
                File.CreateSymbolicLink(link, found[0]);
            }
        }
    }
}
