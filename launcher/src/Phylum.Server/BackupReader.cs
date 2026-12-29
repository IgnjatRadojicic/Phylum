using System.Globalization;
using System.IO.Compression;
using System.Text;
using System.Text.RegularExpressions;
using Phylum.Launcher.Infrastructure;
using Phylum.Launcher.Infrastructure.Files;

namespace Phylum.Server;

/// <summary>Goes back to one of <see cref="BackupKeeper"/>'s packs, while no server runs. What was there until then is put aside, not deleted.</summary>
internal static partial class BackupReader
{
    /// <summary>By hand it goes wrong without a word: SQLite adds what is in the last two to whatever <c>accounts.db</c> lies beside them.</summary>
    private static readonly string[] Accounts = ["accounts.db", "accounts.db-wal", "accounts.db-shm"];

    private const string Key = "profiles.json", Unfinished = ".tmp", AsideStart = "before-restore-";

    /// <param name="file">Its name alone is enough for one in the folder with the backups.</param>
    /// <returns>Where the state until now lies.</returns>
    /// <exception cref="IOException">Nothing has changed.</exception>
    /// <exception cref="InvalidDataException">As above: this is no backup.</exception>
    public static async Task<string> RestoreAsync(LauncherFolders folders, string file, TimeProvider clock, CancellationToken cancellation)
    {
        var path = new[] { file, Path.Combine(BackupKeeper.FolderIn(folders), file) }.FirstOrDefault(File.Exists) ?? throw new FileNotFoundException($"There is no backup {file}.");
        var name = string.Create(CultureInfo.InvariantCulture, $"{AsideStart}{clock.GetUtcNow():yyyyMMdd-HHmmss}");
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
            // These only add, so they come first: whatever goes wrong with them, nothing has changed yet
            await AddPicturesAsync(folders, File.Exists(list) ? await File.ReadAllLinesAsync(list, cancellation) : [], cancellation);
            var saves = SavesIn(folders);
            Directory.CreateDirectory(Path.Combine(coming, saves));
            string[] parts = [saves, Key, .. File.Exists(Path.Combine(coming, Accounts[0])) ? Accounts : []];  // With PostgreSQL they are elsewhere
            foreach (var unpacked in Directory.EnumerateFiles(coming, "*", SearchOption.AllDirectories))
            {
                await using var written = new FileStream(unpacked, FileMode.Open, FileAccess.ReadWrite);
                written.Flush(flushToDisk: true);  // Else a power cut soon after could leave them empty, with nothing left to say so
            }

            // From here on until the mark is gone, there is neither the old nor the new. Whatever happens in between is undone
            await SafeFile.WriteAsync(MarkIn(folders), Encoding.UTF8.GetBytes(string.Join('\n', parts.Where(part => Exists(Path.Combine(folders.Data, part))).Prepend(name))), CancellationToken.None);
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
                File.Delete(MarkIn(folders));
            }
            catch
            {
                UndoHalf(folders);
                throw;
            }
            return aside;
        }
        finally
        {
            if (Directory.Exists(coming) && !IsUnfinished(folders))
            {
                Directory.Delete(coming, recursive: true);
            }
        }
    }

    /// <summary>Whether the data is neither the old nor the new right now. Then no server may start with it.</summary>
    public static bool IsUnfinished(LauncherFolders folders) => File.Exists(MarkIn(folders));

    /// <summary>
    /// If the last one was cut off in the middle, such as by a power cut, everything is put back as it was. Without this, the server would find
    /// no accounts and no key, and make itself new ones. To be called before anything of the data is used.
    /// </summary>
    /// <returns>Whether there was something to undo.</returns>
    /// <exception cref="IOException">It did not work, or the mark is damaged. The server must not start, and nothing was deleted.</exception>
    /// <exception cref="InvalidDataException">As above.</exception>
    public static bool UndoHalf(LauncherFolders folders)
    {
        if (!IsUnfinished(folders))
        {
            // One that was cut off before it had changed anything. The server's key is in there
            foreach (var rest in Directory.Exists(folders.Data) ? Directory.GetDirectories(folders.Data, AsideStart + "*" + Unfinished) : [])
            {
                Directory.Delete(rest, recursive: true);
            }
            return false;
        }
        var lines = File.ReadAllLines(MarkIn(folders));
        var name = lines.FirstOrDefault() ?? "";
        string aside = Path.Combine(folders.Data, name), coming = aside + Unfinished;
        // Two folders are deleted below, so it has to be certain which. An empty name would be the whole data folder
        if (!AsideName().IsMatch(name) || !Directory.Exists(aside) && !Directory.Exists(coming))
        {
            throw new InvalidDataException($"Going back to a backup was cut off in the middle, and {MarkIn(folders)} does not say how to undo it. What was there before is in the newest folder {AsideStart}… beside it. "
                + "Put its contents back by hand, then delete that file.");
        }
        var before = lines.Skip(1).ToHashSet(StringComparer.Ordinal);
        foreach (var part in (string[])[SavesIn(folders), Key, .. Accounts])
        {
            string now = Path.Combine(folders.Data, part), ours = Path.Combine(aside, part), theirs = Path.Combine(coming, part);
            if (Exists(ours))
            {
                Move(now, theirs);  // Out of the backup, which still has it
                Move(ours, now);
            }
            else if (!before.Contains(part) && !Exists(theirs))
            {
                Move(now, theirs);  // There was none, so this one is out of the backup as well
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

    /// <summary>They never change, so those that are there are the right ones.</summary>
    private static async Task AddPicturesAsync(LauncherFolders folders, IReadOnlyList<string> pictures, CancellationToken cancellation)
    {
        Directory.CreateDirectory(folders.HeroPictures);
        var kept = BackupKeeper.PicturesIn(folders);
        foreach (var picture in pictures.Select(Path.GetFileName).OfType<string>().Where(one => File.Exists(Path.Combine(kept, one)) && !File.Exists(Path.Combine(folders.HeroPictures, one))))
        {
            await SafeFile.WriteAsync(Path.Combine(folders.HeroPictures, picture), await File.ReadAllBytesAsync(Path.Combine(kept, picture), cancellation), cancellation);
        }
    }

    [GeneratedRegex(@"\Abefore-restore-[0-9]{8}-[0-9]{6}\z")]
    private static partial Regex AsideName();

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
