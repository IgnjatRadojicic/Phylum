using System.Globalization;
using System.IO.Compression;
using Phylum.Launcher.Infrastructure;

namespace Phylum.Server;

/// <summary>Goes back to one of <see cref="BackupKeeper"/>'s packs, while no server runs. What was there until then is put aside, not deleted.</summary>
internal static class BackupReader
{
    /// <summary>By hand it goes wrong without a word: SQLite adds what is in the last two to whatever <c>accounts.db</c> lies beside them.</summary>
    private static readonly string[] Accounts = ["accounts.db", "accounts.db-wal", "accounts.db-shm"];

    /// <param name="file">Its name alone is enough for one in the folder with the backups.</param>
    /// <returns>Where the state until now lies.</returns>
    /// <exception cref="IOException">Nothing has changed.</exception>
    /// <exception cref="InvalidDataException">As above: this is no backup.</exception>
    public static async Task<string> RestoreAsync(LauncherFolders folders, string file, TimeProvider clock, CancellationToken cancellation)
    {
        var path = new[] { file, Path.Combine(BackupKeeper.FolderIn(folders), file) }.FirstOrDefault(File.Exists) ?? throw new FileNotFoundException($"There is no backup {file}.");
        var name = string.Create(CultureInfo.InvariantCulture, $"before-restore-{clock.GetUtcNow():yyyyMMdd-HHmmss}");
        string aside = Path.Combine(folders.Data, name), coming = aside + ".tmp";
        try
        {
            // First beside it, so that a damaged pack or a full disk changes nothing
            Directory.CreateDirectory(coming, UnixFileMode.UserRead | UnixFileMode.UserWrite | UnixFileMode.UserExecute);
            await ZipFile.ExtractToDirectoryAsync(path, coming, cancellation);
            var list = Path.Combine(coming, BackupKeeper.PictureList);
            if (!File.Exists(Path.Combine(coming, "profiles.json")))
            {
                throw new InvalidDataException("This is no backup of a server.");
            }
            var pictures = File.Exists(list) ? await File.ReadAllLinesAsync(list, cancellation) : [];
            var saves = Path.GetRelativePath(folders.Data, folders.Saves);
            Directory.CreateDirectory(Path.Combine(coming, saves));
            string[] parts = [saves, "profiles.json", .. File.Exists(Path.Combine(coming, Accounts[0])) ? Accounts : []];  // With PostgreSQL they are elsewhere

            foreach (var part in parts)
            {
                Move(Path.Combine(folders.Data, part), Path.Combine(aside, part));
            }
            foreach (var part in parts)
            {
                Move(Path.Combine(coming, part), Path.Combine(folders.Data, part));
            }
            Directory.CreateDirectory(folders.HeroPictures);
            var kept = BackupKeeper.PicturesIn(folders);
            // They never change, so those that are there are the right ones
            foreach (var picture in pictures.Select(Path.GetFileName).OfType<string>().Where(one => File.Exists(Path.Combine(kept, one)) && !File.Exists(Path.Combine(folders.HeroPictures, one))))
            {
                File.Copy(Path.Combine(kept, picture), Path.Combine(folders.HeroPictures, picture));
            }
            return aside;
        }
        finally
        {
            if (Directory.Exists(coming))
            {
                Directory.Delete(coming, recursive: true);
            }
        }
    }

    private static void Move(string from, string to)
    {
        if (Directory.Exists(from) || File.Exists(from))
        {
            Directory.CreateDirectory(Path.GetDirectoryName(to)!);
            Directory.Move(from, to);  // Files as well
        }
    }
}
