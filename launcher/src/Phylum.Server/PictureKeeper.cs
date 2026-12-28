using Microsoft.Extensions.Hosting;
using Microsoft.Extensions.Logging;
using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Domain.Profiles;
using Phylum.Launcher.Infrastructure;

namespace Phylum.Server;

/// <summary>
/// Clears away the pictures of looks that no hero has any more. Each edit of a hero leaves two, and nothing else would ever remove them.
/// </summary>
internal sealed partial class PictureKeeper(LauncherFolders folders, ISaveStore saves, TimeProvider clock, ILogger<PictureKeeper> logger) : BackgroundService
{
    /// <summary>A hero may be edited at this very moment: its pictures are there before its save is. And a look of yesterday may be in somebody's backup.</summary>
    internal static readonly TimeSpan StaysAtLeast = TimeSpan.FromDays(7);

    private static readonly TimeSpan Every = TimeSpan.FromDays(1), AfterStart = TimeSpan.FromMinutes(5);

    protected override async Task ExecuteAsync(CancellationToken stop)
    {
        try
        {
            await Task.Delay(AfterStart, clock, stop);
            using var timer = new PeriodicTimer(Every, clock);
            do
            {
                try
                {
                    LogCleared(await ClearAsync(stop));
                }
                catch (Exception fault) when (fault is IOException or UnauthorizedAccessException or InvalidDataException)
                {
                    LogFailed(fault);  // Nothing is lost by that. Tomorrow again
                }
            }
            while (await timer.WaitForNextTickAsync(stop));
        }
        catch (OperationCanceledException)
        {
            // The program ends
        }
    }

    /// <returns>How many files are gone.</returns>
    /// <exception cref="InvalidDataException">A save cannot be read, so nobody knows which pictures it needs. Then none is removed.</exception>
    internal async Task<int> ClearAsync(CancellationToken cancellation)
    {
        if (!Directory.Exists(folders.HeroPictures) || !Directory.Exists(folders.Saves))
        {
            return 0;
        }
        var before = clock.GetUtcNow().UtcDateTime - StaysAtLeast;
        // First the pictures, then the saves: what is edited meanwhile is too new to be among them
        var old = Directory.EnumerateFiles(folders.HeroPictures, "*.png").Where(path => File.GetLastWriteTimeUtc(path) < before).ToList();
        if (old.Count == 0)
        {
            return 0;
        }
        var needed = new HashSet<HeroLookId>();
        foreach (var path in Directory.EnumerateFiles(folders.Saves, "*.xml"))
        {
            if (!SaveKey.TryCreate(Path.GetFileNameWithoutExtension(path), out var save))
            {
                throw new InvalidDataException($"No save of ours: {path}");
            }
            if (await saves.ReadAsync(save, cancellation) is { } content)
            {
                needed.UnionWith(saves.LooksOf(content));
            }
        }
        var cleared = 0;
        foreach (var path in old.Where(path => LookIn(path) is { } look && !needed.Contains(look)))
        {
            File.Delete(path);
            ++cleared;
        }
        return cleared;
    }

    /// <summary>Such as 4_868937306_large.png. Null for anything else: what we do not know is not ours to remove.</summary>
    private static HeroLookId? LookIn(string path) => Path.GetFileNameWithoutExtension(path).Split('_') is [var hero, var number, "large" or "thumb"]
        && uint.TryParse(hero, out var id) && uint.TryParse(number, out var version) ? new HeroLookId(id, version) : null;

    [LoggerMessage(LogLevel.Information, "{Count} pictures of looks that no hero has any more were cleared away")]
    private partial void LogCleared(int count);

    [LoggerMessage(LogLevel.Warning, "The pictures of heroes could not be cleared up")]
    private partial void LogFailed(Exception fault);
}
