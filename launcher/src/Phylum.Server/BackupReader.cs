using System.Globalization;
using System.IO.Compression;
using System.Text;
using Phylum.Launcher.Infrastructure;
using Phylum.Launcher.Infrastructure.Files;

namespace Phylum.Server;

/// <summary>Goes back to one of <see cref="BackupKeeper"/>'s packs, while no server runs. What was there until then is put aside, not deleted.</summary>
internal static class BackupReader
{
    /// <summary>By hand it goes wrong without a word: SQLite adds what is in the last two to whatever <c>accounts.db</c> lies beside them.</summary>
    private static readonly string[] Accounts = ["accounts.db", "accounts.db-wal", "accounts.db-shm"];

    private const string Key = "profiles.json", Unfinished = ".tmp";

    /// <param name="file">Its name alone is enough for one in the folder with the backups.</param>
    /// <returns>Where the state until now lies.</returns>
    /// <exception cref="IOException">Nothing has changed.</exception>
    /// <exception cref="InvalidDataException">As above: this is no backup.</exception>
    public static async Task<string> RestoreAsync(LauncherFolders folders, string file, TimeProvider clock, CancellationToken cancellation)
    {
        var path = new[] { file, Path.Combine(BackupKeeper.FolderIn(folders), file) }.FirstOrDefault(File.Exists) ?? throw new FileNotFoundException($"There is no backup {file}.");
        var name = string.Create(CultureInfo.InvariantCulture, $"before-restore-{clock.GetUtcNow():yyyyMMdd-HHmmss}");
        string aside = Path.Combine(folders.Data, name), coming = aside + Unfinished;
        try
        {
            // First beside it, so that a damaged pack or a full disk changes nothing
            Directory.CreateDirectory(coming, UnixFileMode.UserRead | UnixFileMode.UserWrite | UnixFileMode.UserExecute);
            await ZipFile.ExtractToDirectoryAsync(path, coming, cancellation);
            var list = Path.Combine(coming, BackupKeeper.PictureList);
            if (!File.Exists(Path.Combine(coming, Key)))
            {
                throw new InvalidDataException("This is no backup of a server.");
            }
            var pictures = File.Exists(list) ? await File.ReadAllLinesAsync(list, cancellation) : [];
            var saves = SavesIn(folders);
            Directory.CreateDirectory(Path.Combine(coming, saves));
            string[] parts = [saves, Key, .. File.Exists(Path.Combine(coming, Accounts[0])) ? Accounts : []];  // With PostgreSQL they are elsewhere

            // From here on until the mark is gone, there is neither the old nor the new. Whatever happens in between is undone
            await SafeFile.WriteAsync(MarkIn(folders), Encoding.UTF8.GetBytes(name), CancellationToken.None);
            try
            {
                foreach (var part in parts)
                {
                    Move(Path.Combine(folders.Data, part), Path.Combine(aside, part));
                }
                foreach (var part in parts)
                {
                    Move(Path.Combine(coming, part), Path.Combine(folders.Data, part));
                }
            }
            catch
            {
                UndoHalf(folders);
                throw;
            }
            File.Delete(MarkIn(folders));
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

    /// <summary>
    /// If the last one was cut off in the middle, such as by a power cut, everything is put back as it was. Without this, the server would find
    /// no accounts and no key, and make itself new ones. To be called before anything of the data is used.
    /// </summary>
    /// <returns>Whether there was something to undo.</returns>
    public static bool UndoHalf(LauncherFolders folders)
    {
        if (!File.Exists(MarkIn(folders)))
        {
            return false;
        }
        var aside = Path.Combine(folders.Data, Path.GetFileName(File.ReadAllText(MarkIn(folders)).Trim()));
        var coming = aside + Unfinished;
        foreach (var part in (string[])[SavesIn(folders), Key, .. Accounts])
        {
            string now = Path.Combine(folders.Data, part), before = Path.Combine(aside, part);
            if (Exists(before))
            {
                Move(now, Path.Combine(coming, part));  // Out of the backup, which still has it
                Move(before, now);
            }
        }
        File.Delete(MarkIn(folders));
        foreach (var folder in (string[])[coming, aside])
        {
            if (Directory.Exists(folder))
            {
                Directory.Delete(folder, recursive: true);  // Nothing of ours is in there any more
            }
        }
        return true;
    }

    private static string MarkIn(LauncherFolders folders) => Path.Combine(folders.Data, "restore-unfinished");

    private static string SavesIn(LauncherFolders folders) => Path.GetRelativePath(folders.Data, folders.Saves);

    private static bool Exists(string path) => Directory.Exists(path) || File.Exists(path);

    private static void Move(string from, string to)
    {
        if (Exists(from))
        {
            Directory.CreateDirectory(Path.GetDirectoryName(to)!);
            Directory.Move(from, to);  // Files as well
        }
    }
}
