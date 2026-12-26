using System.Data.Common;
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

    private string Folder => Path.Combine(folders.Data, "backups");

    protected override async Task ExecuteAsync(CancellationToken stop)
    {
        try
        {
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
                catch (Exception fault) when (fault is IOException or UnauthorizedAccessException or DbException)
                {
                    LogFailed(fault);  // Such as a full disk. The game goes on, and the next hour may be better
                    await Task.Delay(TimeSpan.FromHours(1), clock, stop);
                }
            }
        }
        catch (OperationCanceledException)
        {
            // The program ends
        }
    }

    /// <returns>The new file's name.</returns>
    internal async Task<string> KeepAsync(CancellationToken cancellation)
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
                    if (options.Database == DatabaseKind.Sqlite)
                    {
                        await AddAccountsAsync(pack, cancellation);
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
        foreach (var old in Kept().SkipLast(options.BackupsKept))
        {
            File.Delete(old);
        }
        return name;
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
        return new[] { folders.Saves, folders.HeroPictures }.Where(Directory.Exists).SelectMany(Directory.EnumerateFiles)
            .Where(path => Path.GetExtension(path) is ".xml" or ".png").Append(profiles).Where(File.Exists);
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
