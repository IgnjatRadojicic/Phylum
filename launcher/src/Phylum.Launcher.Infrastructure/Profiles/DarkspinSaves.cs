using Microsoft.Data.Sqlite;
using Microsoft.Extensions.Logging;
using Phylum.Launcher.Application.Common;
using Phylum.Launcher.Application.Games;
using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Infrastructure.Profiles;

/// <summary>
/// Darkspin (github.com/darkspinnet/darkspin) puts a folder of its own into that of the game, with one SQLite database for all local profiles.
/// This goes by the tables in its server/sporenet/sqlstore/schema.go of December 29, 2026.
/// </summary>
internal sealed partial class DarkspinSaves(GameService games, IGameFolders folders, ILogger<DarkspinSaves> logger) : IDarkspinSaves
{
    private const string Folder = "darkspin", Database = "darkspin.db";

    public async Task<bool> AreThereAsync(CancellationToken cancellation) => await FindAsync(cancellation) is not null;

    public async Task<Result<DarkspinProfile[], ProfileError>> ReadAsync(CancellationToken cancellation)
    {
        if (await FindAsync(cancellation) is not { } folder)
        {
            return ProfileError.NotFound;
        }
        // From a copy. Even reading would leave files beside the original, and nothing of theirs is ours to change
        var copy = Directory.CreateTempSubdirectory("phylum-darkspin-");
        try
        {
            var path = Path.Combine(copy.FullName, Database);
            foreach (var ending in (string[])["", "-wal"])  // What was written last stays in the second file until Darkspin is closed
            {
                var source = Path.Combine(folder, "saves", Database + ending);
                if (File.Exists(source))
                {
                    await CopyAsync(source, path + ending, cancellation);
                }
            }
            return await Task.Run(() => Read(path, Path.Combine(folder, "creature_png")), cancellation);
        }
        catch (Exception fault) when (fault is SqliteException or IOException or UnauthorizedAccessException)
        {
            LogUnreadable(fault);
            return ProfileError.DarkspinUnreadable;
        }
        catch (Exception fault) when (fault is KeyNotFoundException or InvalidCastException or FormatException or OverflowException)
        {
            LogUnknown(fault);
            return ProfileError.DarkspinUnknown;
        }
        finally
        {
            copy.Delete(recursive: true);
        }
    }

    private async Task<string?> FindAsync(CancellationToken cancellation)
    {
        var known = await games.GetAsync(cancellation) is { } game ? (string[])[game.Folder] : [];
        return known.Concat(await folders.SuggestAsync(cancellation)).Select(game => Path.Combine(game, Folder))
            .FirstOrDefault(folder => File.Exists(Path.Combine(folder, "saves", Database)));
    }

    private static async Task CopyAsync(string from, string to, CancellationToken cancellation)
    {
        await using var source = new FileStream(from, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete);  // It may be running
        await using var target = File.Create(to);
        await source.CopyToAsync(target, cancellation);
    }

    private static DarkspinProfile[] Read(string path, string pictures)
    {
        using var database = new SqliteConnection(new SqliteConnectionStringBuilder { DataSource = path, Pooling = false }.ToString());
        database.Open();
        if (Rows(database, "PRAGMA quick_check(1)").Single().Values.Single() as string != "ok")
        {
            throw new IOException("The copy is damaged, perhaps because Darkspin was just writing.");
        }
        // A table that is not there is a version that we do not know, and not a damaged file
        var tables = Rows(database, "SELECT name FROM sqlite_master WHERE type = 'table'").Select(table => (string)table["name"]).ToHashSet();
        foreach (var table in (string[])["user", "creature", "part", "squad", "squad_creature"])
        {
            if (!tables.Contains(table))
            {
                throw new KeyNotFoundException($"There is no table {table}.");
            }
        }

        var profiles = new List<DarkspinProfile>();
        foreach (var user in Rows(database, "SELECT * FROM \"user\" ORDER BY id"))
        {
            Row[] Of(string table, string order) => [.. Rows(database, $"SELECT * FROM {table} WHERE user_id = $user ORDER BY {order}", user.Number("id"))];
            var isDeleted = user.ContainsKey("trmt_id") && user.Number("trmt_id") != 0;  // It keeps them for 120 days
            if (!isDeleted && DarkspinSave.Convert(user, Of("creature", "id"), Of("part", "position"), Of("squad", "slot"), Of("squad_creature", "squad_id, position"),
                tables.Contains("user_stat") ? Of("user_stat", "user_id").FirstOrDefault() : null, pictures) is { } profile)
            {
                profiles.Add(profile);
            }
        }
        return [.. profiles];
    }

    private static IEnumerable<Row> Rows(SqliteConnection database, string query, long? user = null)
    {
        using var command = database.CreateCommand();
        command.CommandText = query;
        if (user is not null)
        {
            command.Parameters.AddWithValue("$user", user);
        }
        using var reader = command.ExecuteReader();
        while (reader.Read())
        {
            var row = new Row();
            for (var i = 0; i < reader.FieldCount; ++i)
            {
                row[reader.GetName(i)] = reader.GetValue(i);
            }
            yield return row;
        }
    }

    [LoggerMessage(LogLevel.Warning, "Darkspin's saves could not be read")]
    private partial void LogUnreadable(Exception fault);

    [LoggerMessage(LogLevel.Warning, "Darkspin's saves are not as we know them")]
    private partial void LogUnknown(Exception fault);
}

/// <summary>One row of a table. A column that is not there throws a <see cref="KeyNotFoundException"/>: then its version is one we do not know.</summary>
internal sealed class Row : Dictionary<string, object>
{
    public long Number(string column) => (long)this[column];

    public double Amount(string column) => this[column] is long whole ? whole : (double)this[column];

    public string Text(string column) => (string)this[column];
}
