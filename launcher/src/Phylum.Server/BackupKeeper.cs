using System.Globalization;
using System.IO.Compression;
using System.Xml;
using Microsoft.Extensions.Hosting;
using Microsoft.Extensions.Logging;
using Phylum.Launcher.Infrastructure;
using Phylum.Server.Accounts;

namespace Phylum.Server;

/// <summary>
/// Packs all progress, the heroes' pictures and the server's key into one file, again and again, and keeps the last ones. They lie on
/// the same disk: against a lost disk, somebody has to copy them elsewhere.
/// </summary>
internal sealed partial class BackupKeeper(LauncherFolders folders, ServerOptions options, AccountStore accounts, TimeProvider clock, ILogger<BackupKeeper> logger) : BackgroundService
{
    private const string Start = "phylum-", Ending = ".zip", TimeFormat = "yyyyMMdd-HHmmss";
    private const int Tries = 5;

    /// <summary>Not before the server has made its key, and never in the way of the start.</summary>
    private static readonly TimeSpan AfterStart = TimeSpan.FromMinutes(1);

    /// <summary>In each pack: which pictures belong to it.</summary>
    internal const string PictureList = "pictures.txt";

    private readonly SemaphoreSlim _oneAtATime = new(1);
    private readonly CancellationTokenSource _stopping = new();
    private Task _extra = Task.CompletedTask;

    /// <summary>Whether one is being made right now.</summary>
    public bool IsBusy => _oneAtATime.CurrentCount == 0;

    /// <summary>Waits for one that is being made, so that no half of it is left behind: the server's key is in there.</summary>
    public override async Task StopAsync(CancellationToken cancellationToken)
    {
        await _stopping.CancelAsync();
        await base.StopAsync(cancellationToken);
        await _extra;
    }

    public override void Dispose()
    {
        _stopping.Dispose();
        _oneAtATime.Dispose();
        base.Dispose();
    }

    /// <summary>One more, now. It can take minutes, so nobody waits for it: <see cref="Packs"/> has it when it is done.</summary>
    public void KeepSoon() => _extra = Task.Run(async () =>
    {
        try
        {
            LogKept(await KeepAsync(_stopping.Token));
        }
        catch (OperationCanceledException)
        {
            // The program ends
        }
#pragma warning disable CA1031  // Nobody waits for this one, so it has to tell itself
        catch (Exception fault)
        {
            LogFailed(fault);
        }
#pragma warning restore CA1031
    });

    /// <summary>The newest first.</summary>
    public IReadOnlyList<BackupView> Packs() => [.. Kept().Reverse().Select(path => new BackupView(Path.GetFileName(path), TimeOf(path)!.Value.UtcDateTime, new FileInfo(path).Length, PlayersIn(path)))];

    /// <summary>Null if the pack is damaged.</summary>
    private static int? PlayersIn(string path)
    {
        try
        {
            using var pack = ZipFile.OpenRead(path);
            return pack.Entries.Count(entry => entry.Name.EndsWith(".xml", StringComparison.Ordinal));
        }
        catch (Exception fault) when (fault is IOException or InvalidDataException)
        {
            return null;
        }
    }

    private string Folder => FolderIn(folders);

    internal static string FolderIn(LauncherFolders folders) => Path.Combine(folders.Data, "backups");

    private string Pictures => PicturesIn(folders);

    /// <summary>Beside the packs, each only once.</summary>
    internal static string PicturesIn(LauncherFolders folders) => Path.Combine(FolderIn(folders), "pictures");

    protected override async Task ExecuteAsync(CancellationToken stop)
    {
        try
        {
            ClearUnfinished();
            await Task.Delay(AfterStart, clock, stop);
            while (true)
            {
                var due = (Last() ?? DateTimeOffset.MinValue) + options.BackupEvery - clock.GetUtcNow();
                if (due > TimeSpan.Zero)
                {
                    await Task.Delay(due < TimeSpan.FromDays(20) ? due : TimeSpan.FromDays(20), clock, stop);
                    continue;
                }
                try
                {
                    LogKept(await KeepAsync(stop));
                }
#pragma warning disable CA1031  // Such as a full disk, or one of the older packs that is damaged. The game goes on all the same
                catch (Exception fault) when (!stop.IsCancellationRequested)
                {
                    LogFailed(fault);  // The next hour may be better
                    await Task.Delay(TimeSpan.FromHours(1), clock, stop);
                }
#pragma warning restore CA1031
            }
        }
        catch (OperationCanceledException)
        {
            // The program ends
        }
    }

    /// <param name="spare">The name of one that must stay, even if it is the oldest.</param>
    /// <returns>The new file's name.</returns>
    internal async Task<string> KeepAsync(CancellationToken cancellation, string? spare = null)
    {
        await _oneAtATime.WaitAsync(cancellation);
        try
        {
            return await PackAsync(spare, cancellation);
        }
        finally
        {
            _oneAtATime.Release();
        }
    }

    private async Task<string> PackAsync(string? spare, CancellationToken cancellation)
    {
        Directory.CreateDirectory(Folder);
        var name = Start + clock.GetUtcNow().ToString(TimeFormat, CultureInfo.InvariantCulture) + Ending;
        var unfinished = Path.Combine(Folder, name + ".tmp");
        try
        {
            // The server's key is in it, so it is for this user only
            var rights = new FileStreamOptions { Mode = FileMode.Create, Access = FileAccess.ReadWrite, UnixCreateMode = UnixFileMode.UserRead | UnixFileMode.UserWrite };
            await using (var file = new FileStream(unfinished, rights))
            {
                await using (var pack = new ZipArchive(file, ZipArchiveMode.Create, leaveOpen: true))
                {
                    await using (var list = new StreamWriter(await pack.CreateEntry(PictureList).OpenAsync(cancellation)))
                    {
                        foreach (var picture in KeepPictures())
                        {
                            await list.WriteLineAsync(picture);
                        }
                    }
                    // Before the progress. Something that an admin gives meanwhile is then at most given again, and the game server knows that it has it.
                    // The other way round it would be missing, and count as given
                    if (options.Database == DatabaseKind.Sqlite)
                    {
                        await AddAccountsAsync(pack, cancellation);
                    }
                    foreach (var path in Files())
                    {
                        if (await ReadAsync(path, cancellation) is not { } content)
                        {
                            LogSkipped(path);
                            continue;
                        }
                        await using var entry = await pack.CreateEntry(Path.GetRelativePath(folders.Data, path).Replace('\\', '/')).OpenAsync(cancellation);
                        await entry.WriteAsync(content, cancellation);
                    }
                }
                file.Flush(flushToDisk: true);
            }
            File.Move(unfinished, Path.Combine(Folder, name), overwrite: true);
        }
        finally
        {
            File.Delete(unfinished);
        }
        foreach (var old in Kept().SkipLast(options.BackupsKept).Where(path => Path.GetFileName(path) != spare && Path.GetFileName(path) != BackupWish.NameIn(folders)))
        {
            File.Delete(old);
        }
        await ClearPicturesAsync(cancellation);
        return name;
    }

    /// <summary>
    /// The pictures of heroes stand beside the packs, each only once: they never change, and in every pack they would take many times the room.
    /// </summary>
    /// <returns>The names of those that belong to the pack of now.</returns>
    private List<string> KeepPictures()
    {
        var names = new List<string>();
        if (!Directory.Exists(folders.HeroPictures))
        {
            return names;
        }
        Directory.CreateDirectory(Pictures);
        foreach (var path in Directory.EnumerateFiles(folders.HeroPictures, "*.png"))
        {
            var (name, copy) = (Path.GetFileName(path), Path.Combine(Pictures, Path.GetFileName(path)));
            if (!File.Exists(copy))
            {
                try
                {
                    File.Copy(path, copy + ".tmp", overwrite: true);
                    File.Move(copy + ".tmp", copy);
                }
                catch (FileNotFoundException)
                {
                    continue;  // Cleared away at this moment. No hero has it any more
                }
            }
            names.Add(name);
        }
        return names;
    }

    /// <summary>Of one that was killed while it packed.</summary>
    private void ClearUnfinished()
    {
        try
        {
            foreach (var half in Directory.Exists(Folder) ? Directory.GetFiles(Folder, "*.tmp") : [])
            {
                File.Delete(half);
            }
        }
        catch (Exception fault) when (fault is IOException or UnauthorizedAccessException)
        {
            LogFailed(fault);
        }
    }

    /// <summary>Those that no pack needs any more. If one of the packs cannot be read, all stay.</summary>
    private async Task ClearPicturesAsync(CancellationToken cancellation)
    {
        if (!Directory.Exists(Pictures))
        {
            return;
        }
        var needed = new HashSet<string>(StringComparer.Ordinal);
        foreach (var path in Kept())
        {
            try
            {
                await using var pack = await ZipFile.OpenReadAsync(path, cancellation);
                if (pack.GetEntry(PictureList) is { } entry)  // The packs from before have the pictures in them
                {
                    using var list = new StreamReader(await entry.OpenAsync(cancellation));
                    needed.UnionWith((await list.ReadToEndAsync(cancellation)).Split('\n', StringSplitOptions.RemoveEmptyEntries | StringSplitOptions.TrimEntries));
                }
            }
            catch (InvalidDataException)
            {
                return;
            }
        }
        foreach (var path in Directory.EnumerateFiles(Pictures).Where(path => !needed.Contains(Path.GetFileName(path))))
        {
            File.Delete(path);
        }
    }

    /// <summary>After the progress: a player whose account is in the pack but not their progress begins anew. The other way round, nobody could reach it.</summary>
    private async Task AddAccountsAsync(ZipArchive pack, CancellationToken cancellation)
    {
        var copy = Path.Combine(Folder, "accounts.tmp");
        File.Delete(copy);
        try
        {
            await accounts.CopyAsync(copy, cancellation);
            await pack.CreateEntryFromFileAsync(copy, Path.GetFileName(accounts.File), cancellation);
        }
        finally
        {
            File.Delete(copy);
        }
    }

    private IEnumerable<string> Files()
    {
        var profiles = Path.Combine(folders.Data, "profiles.json");
        return new[] { folders.Saves }.Where(Directory.Exists).SelectMany(Directory.EnumerateFiles)
            .Where(path => Path.GetExtension(path) == ".xml").Append(profiles).Where(File.Exists);
    }

    /// <summary>The game server writes meanwhile. A save that is only half there is read again.</summary>
    private static async Task<byte[]?> ReadAsync(string path, CancellationToken cancellation)
    {
        for (var i = 0; i < Tries; ++i)
        {
            try
            {
                var content = await File.ReadAllBytesAsync(path, cancellation);
                if (Path.GetExtension(path) != ".xml" || IsWhole(content))
                {
                    return content;
                }
            }
            catch (IOException)
            {
                // Gone, or being written
            }
            await Task.Delay(200, cancellation);
        }
        return null;
    }

    private static bool IsWhole(byte[] xml)
    {
        try
        {
            using var reader = XmlReader.Create(new MemoryStream(xml), new XmlReaderSettings { DtdProcessing = DtdProcessing.Prohibit, XmlResolver = null });
            while (reader.Read())
            {
                // To its end
            }
            return true;
        }
        catch (XmlException)
        {
            return false;
        }
    }

    /// <summary>The oldest first.</summary>
    private IReadOnlyList<string> Kept() => Directory.Exists(Folder)
        ? [.. Directory.GetFiles(Folder, Start + "*" + Ending).Where(path => TimeOf(path) is not null).Order(StringComparer.Ordinal)]
        : [];

    private DateTimeOffset? Last() => Kept() is [.., var last] ? TimeOf(last) : null;

    private static DateTimeOffset? TimeOf(string path) =>
        DateTimeOffset.TryParseExact(Path.GetFileNameWithoutExtension(path)[Start.Length..], TimeFormat, CultureInfo.InvariantCulture, DateTimeStyles.AssumeUniversal, out var time) ? time : null;

    [LoggerMessage(LogLevel.Information, "Backup made: {Name}")]
    private partial void LogKept(string name);

    [LoggerMessage(LogLevel.Error, "The backup could not be made")]
    private partial void LogFailed(Exception fault);

    [LoggerMessage(LogLevel.Warning, "Not in the backup, because it is damaged or gone: {Path}")]
    private partial void LogSkipped(string path);
}
