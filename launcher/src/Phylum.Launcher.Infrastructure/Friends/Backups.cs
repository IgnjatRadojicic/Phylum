using System.Globalization;
using System.Xml.Linq;
using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Domain.Profiles;
using Phylum.Launcher.Infrastructure.Files;
using Phylum.Launcher.Infrastructure.Playing;
using Phylum.Launcher.Infrastructure.Profiles;

namespace Phylum.Launcher.Infrastructure.Friends;

/// <summary>Copies of a save from before another one took its place. The last ten of each.</summary>
internal sealed class Backups(LauncherFolders folders, SavesLock savesLock, LeftoverServers leftovers, ISaveStore saves) : ISaveBackups
{
    /// <summary>The host's copies of friends' saves. Not for the player: they are the friends'.</summary>
    public const string BeforeFriendsCame = "before-friends-came";

    private const int Most = 10;
    private const string TimeFormat = "yyyyMMdd-HHmmss-fff";

    private static readonly (BackupReason Reason, string Kind)[] Own = [(BackupReason.BeforeVisit, "before-visit"), (BackupReason.BeforeRestore, "before-restore")];

    public static Task KeepAsync(LauncherFolders folders, BackupReason reason, SaveKey save, byte[] content, CancellationToken cancellation) =>
        KeepAsync(folders, KindOf(reason), save, content, cancellation);

    public static async Task KeepAsync(LauncherFolders folders, string kind, SaveKey save, byte[] content, CancellationToken cancellation)
    {
        var folder = Path.Combine(folders.Data, kind);
        var time = DateTime.UtcNow.ToString(TimeFormat, CultureInfo.InvariantCulture);
        var name = $"{save.Value}-{time}.xml";
        await SafeFile.WriteAsync(Path.Combine(folder, name), content, cancellation);
        // The new one is not always the last by its name: the clock may have been ahead when an earlier one was made
        var files = FilesOf(folder, save).Where(path => Path.GetFileName(path) != name).ToList();
        if (files.Count > 0 && (await File.ReadAllBytesAsync(files[^1], cancellation)).AsSpan().SequenceEqual(content))
        {
            File.Delete(files[^1]);  // Else a few visits that changed nothing would push out the copies that matter
            files.RemoveAt(files.Count - 1);
        }
        foreach (var old in files.SkipLast(Most - 1))
        {
            File.Delete(old);
        }
    }

    /// <summary>The copies of one kind, the oldest first.</summary>
    public static IEnumerable<(DateTimeOffset Taken, string Path)> Kept(LauncherFolders folders, string kind, SaveKey save) =>
        FilesOf(Path.Combine(folders.Data, kind), save).Select(path => (TimeOf(path, save)!.Value, path));

    /// <summary>All of the player's own. For a profile that is deleted.</summary>
    public static void DeleteAll(LauncherFolders folders, SaveKey save)
    {
        foreach (var path in Own.SelectMany(own => FilesOf(Path.Combine(folders.Data, own.Kind), save)))
        {
            File.Delete(path);
        }
    }

    public async Task<IReadOnlyList<SaveBackup>> ListAsync(SaveKey save, CancellationToken cancellation)
    {
        var found = new List<SaveBackup>();
        foreach (var (reason, kind) in Own)
        {
            foreach (var path in FilesOf(Path.Combine(folders.Data, kind), save))
            {
                if (await ReadAsync(path, cancellation) is { } user)
                {
                    found.Add(new SaveBackup(Path.Combine(kind, Path.GetFileName(path)), TimeOf(path, save)!.Value, reason, ServerSave.Contents(user)));
                }
            }
        }
        return [.. found.OrderByDescending(backup => backup.Taken)];
    }

    public async Task<RestoreError?> RestoreAsync(SaveKey save, SaveBackup backup, CancellationToken cancellation)
    {
        // Neither a server nor a visit may write to the same progress meanwhile
        using var alone = savesLock.TryTake();
        if (alone is null)
        {
            return RestoreError.AlreadyPlaying;
        }
        await leftovers.CloseAsync(cancellation);  // One that a crashed launcher left would write what it remembers over this
        // Found again in place of believing the name: it must be one of this player's
        var path = FilesOf(Path.Combine(folders.Data, KindOf(backup.Reason)), save).FirstOrDefault(path => Path.GetFileName(path) == Path.GetFileName(backup.Id));
        if (path is null || await ReadAsync(path, cancellation) is not { } user)
        {
            return RestoreError.NotThere;
        }
        try
        {
            if (await saves.ReadAsync(save, cancellation) is { } now)
            {
                await KeepAsync(folders, BackupReason.BeforeRestore, save, now, cancellation);
            }
        }
        catch (InvalidDataException)
        {
            // What is there now is damaged, which may be the very reason for this
        }
        await new Restored(folders).MarkAsync(save, cancellation);  // First: without it a host's older copy could win over this one
        await saves.WriteAsync(save, ServerSave.WithoutPassword(user), cancellation);
        return null;
    }

    public async Task<SaveContents?> ReadNowAsync(SaveKey save, CancellationToken cancellation)
    {
        try
        {
            return await saves.ReadAsync(save, cancellation) is { } now && ServerSave.Read(now) is { } user ? ServerSave.Contents(user) : null;
        }
        catch (InvalidDataException)
        {
            return null;
        }
    }

    /// <summary>Null if it is damaged, or gone since we looked.</summary>
    private static async Task<XElement?> ReadAsync(string path, CancellationToken cancellation)
    {
        try
        {
            return ServerSave.Read(await File.ReadAllBytesAsync(path, cancellation));
        }
        catch (IOException)
        {
            return null;
        }
    }

    private static string KindOf(BackupReason reason) => Array.Find(Own, own => own.Reason == reason).Kind;

    /// <summary>The oldest first.</summary>
    private static IEnumerable<string> FilesOf(string folder, SaveKey save) => Directory.Exists(folder)
        ? Directory.GetFiles(folder, "*.xml").Where(path => TimeOf(path, save) is not null).Order(StringComparer.Ordinal)
        : [];

    /// <summary>Null if it is another save's: one name can be the start of another.</summary>
    private static DateTimeOffset? TimeOf(string path, SaveKey save)
    {
        var name = Path.GetFileNameWithoutExtension(path);
        return name.StartsWith(save.Value + "-", StringComparison.Ordinal)
            && DateTimeOffset.TryParseExact(name[(save.Value.Length + 1)..], TimeFormat, CultureInfo.InvariantCulture, DateTimeStyles.AssumeUniversal, out var time) ? time : null;
    }
}
