using System.Globalization;
using Phylum.Launcher.Domain.Profiles;
using Phylum.Launcher.Infrastructure.Files;

namespace Phylum.Launcher.Infrastructure.Friends;

/// <summary>Copies of a save from before another computer's took its place. The last ten of each.</summary>
internal static class Backups
{
    private const int Most = 10;

    public static async Task KeepAsync(LauncherFolders folders, string kind, SaveKey save, byte[] content, CancellationToken cancellation)
    {
        var folder = Path.Combine(folders.Data, kind);
        var time = DateTime.UtcNow.ToString("yyyyMMdd-HHmmss-fff", CultureInfo.InvariantCulture);
        await SafeFile.WriteAsync(Path.Combine(folder, $"{save.Value}-{time}.xml"), content, cancellation);
        foreach (var old in Directory.GetFiles(folder, $"{save.Value}-*.xml").Order(StringComparer.Ordinal).SkipLast(Most))
        {
            File.Delete(old);
        }
    }
}
