using System.Globalization;
using System.Text.Json;
using Microsoft.Data.Sqlite;
using Phylum.Launcher.Infrastructure;
using Phylum.Launcher.Infrastructure.Files;

namespace Phylum.Server;

/// <summary>
/// Going back to a backup needs a server that is off, and the panel can only ask one that is on. So it leaves a wish here and restarts the
/// server, which does it at its start, before anything of the data is open.
/// </summary>
internal sealed class BackupWish(LauncherFolders folders, TimeProvider clock)
{
    /// <summary>A restart takes three minutes at most. An older wish is one that was forgotten, and must not surprise anybody weeks later.</summary>
    private static readonly TimeSpan Holds = TimeSpan.FromMinutes(15);

    private string Wish => PlaceIn(folders);

    private static string PlaceIn(LauncherFolders folders) => Path.Combine(folders.Data, "restore-next");

    /// <summary>Which backup must not be deleted now, whatever comes. Null: nobody has wished for one.</summary>
    public static string? NameIn(LauncherFolders folders) => File.Exists(PlaceIn(folders)) && File.ReadAllLines(PlaceIn(folders)) is [_, var name] ? name : null;

    private string Outcome => Path.Combine(folders.Data, "restore-last.json");

    public Task LeaveAsync(string name, CancellationToken cancellation) => SafeFile.WriteAsync(Wish, System.Text.Encoding.UTF8.GetBytes(string.Create(CultureInfo.InvariantCulture, $"{clock.GetUtcNow():O}\n{name}")), cancellation);

    public void TakeBack() => File.Delete(Wish);

    /// <summary>How the last one went. Null: there was none.</summary>
    public async Task<RestoreView?> LastAsync(CancellationToken cancellation)
    {
        try
        {
            return File.Exists(Outcome) ? JsonSerializer.Deserialize(await File.ReadAllBytesAsync(Outcome, cancellation), DeskJson.Default.RestoreView) : null;
        }
        catch (JsonException)
        {
            return null;
        }
    }

    /// <summary>Only while nothing else uses the data. If it does not work, the server starts with what it had.</summary>
    /// <param name="keep">Makes a backup of how it is now, without deleting the one with this name to make room for it.</param>
    /// <exception cref="IOException">The data is neither the old nor the new, and the server must not start.</exception>
    /// <exception cref="InvalidDataException">As above.</exception>
    /// <returns>What to write into the log, or null if nobody has wished for anything.</returns>
    public async Task<string?> FulfilAsync(Func<string, CancellationToken, Task<string>> keep, CancellationToken cancellation)
    {
        if (BackupReader.UndoHalf(folders))
        {
            File.Delete(Wish);
            await TellAsync(new RestoreView("a backup", clock.GetUtcNow().UtcDateTime, "It was cut off in the middle, so everything was put back as it was.", null), cancellation);
            return "Going back to a backup was cut off in the middle. Everything is as it was before that.";
        }
        if (!File.Exists(Wish))
        {
            return null;
        }
        var lines = await File.ReadAllLinesAsync(Wish, cancellation);
        File.Delete(Wish);  // First of all: if it goes wrong in a way that ends the program, the next start must not do it again
        if (lines is not [var time, var name] || !DateTimeOffset.TryParse(time, CultureInfo.InvariantCulture, DateTimeStyles.RoundtripKind, out var at) || clock.GetUtcNow() - at > Holds)
        {
            return "Somebody wanted to go back to a backup, but that was too long ago. Nothing has changed.";
        }
        // Until there is something better to say: the program may be ended by force on the way
        await TellAsync(new RestoreView(name, clock.GetUtcNow().UtcDateTime, "It was cut off before anything had changed.", null), cancellation);
        string? problem = null, aside = null, notKept = null;
        try
        {
            await keep(name, cancellation);  // So that this can be undone in the same way
        }
        catch (Exception fault) when (IsOfTheDisk(fault))
        {
            notKept = fault.Message;  // What is there may be damaged, and that may be why they want to go back. It is put aside all the same
        }
        // The backup above has opened the database, and .NET keeps such connections for later. They would go on with the file that is put aside now,
        // and the server would run with the accounts that it should have left behind
        SqliteConnection.ClearAllPools();
        try
        {
            aside = Path.GetFileName(await BackupReader.RestoreAsync(folders, name, clock, cancellation));
        }
        catch (Exception fault) when (IsOfTheDisk(fault) && !BackupReader.IsUnfinished(folders))
        {
            problem = fault.Message;
        }
        await TellAsync(new RestoreView(name, clock.GetUtcNow().UtcDateTime, problem, aside), cancellation);
        return problem is null ? $"The server is back to how it was in {name}. What was there before is in {aside}{(notKept is null ? " and in a backup" : $", but no backup of it could be made: {notKept}")}." : $"Going back to {name} did not work, and nothing has changed: {problem}";
    }

    private Task TellAsync(RestoreView outcome, CancellationToken cancellation) => SafeFile.WriteAsync(Outcome, JsonSerializer.SerializeToUtf8Bytes(outcome, DeskJson.Default.RestoreView), cancellation);

    private static bool IsOfTheDisk(Exception fault) => fault is IOException or UnauthorizedAccessException or InvalidDataException or System.Data.Common.DbException;
}
