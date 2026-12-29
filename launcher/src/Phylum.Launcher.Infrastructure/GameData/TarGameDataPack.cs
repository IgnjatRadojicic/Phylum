using System.Formats.Tar;
using System.IO.Compression;
using Phylum.Launcher.Application.GameData;

namespace Phylum.Launcher.Infrastructure.GameData;

/// <summary>Its content goes into the folder "game-data" beside a server's compose.yaml (docs/hosting.md).</summary>
internal sealed class TarGameDataPack(LauncherFolders folders) : IGameDataPack
{
    /// <summary>Only what the setup has taken out of the game. In the same folder are the players' own accounts, and pictures of the heroes that they have made.</summary>
    private static readonly string[] Parts = ["serverdata", "www/static/template_png", "www/static/avatar_png", "pictures"];

    private const string Root = "game-data";

    public async Task WriteAsync(Stream target, IProgress<double> progress, CancellationToken cancellation)
    {
        var data = Path.Combine(folders.Server, "data");
        var files = Parts.Select(part => Path.Combine(data, part)).Where(Directory.Exists)
            .SelectMany(part => Directory.EnumerateFiles(part, "*", SearchOption.AllDirectories)).Order(StringComparer.Ordinal).ToList();
        await using var packed = new GZipStream(target, CompressionLevel.Optimal, leaveOpen: true);
        await using var tar = new TarWriter(packed, TarEntryFormat.Pax, leaveOpen: true);
        for (var i = 0; i < files.Count; ++i)
        {
            await using var content = File.OpenRead(files[i]);
            // Made by hand: from the file itself, it would take over who owns it here, with their name
            await tar.WriteEntryAsync(new PaxTarEntry(TarEntryType.RegularFile, $"{Root}/{Path.GetRelativePath(data, files[i]).Replace('\\', '/')}")
            {
                DataStream = content,
                Mode = UnixFileMode.UserRead | UnixFileMode.UserWrite | UnixFileMode.GroupRead | UnixFileMode.OtherRead,
                ModificationTime = DateTimeOffset.UnixEpoch,
            }, cancellation);
            if (i % 100 == 0)
            {
                progress.Report((double)i / files.Count);
            }
        }
    }
}
