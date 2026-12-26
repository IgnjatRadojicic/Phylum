using Microsoft.Data.Sqlite;
using Microsoft.EntityFrameworkCore;
using Phylum.Launcher.Infrastructure;

namespace Phylum.Server.Accounts;

internal enum DatabaseKind
{
    /// <summary>One file in the data folder. Nothing to set up.</summary>
    Sqlite,
    PostgreSql,
}

/// <summary>Opens the database, whichever the admin has chosen.</summary>
internal sealed class AccountStore(LauncherFolders folders, ServerOptions options) : IDisposable
{
    private readonly SemaphoreSlim _oneChange = new(1);

    public string File => Path.Combine(folders.Data, "accounts.db");

    public void Dispose() => _oneChange.Dispose();

    /// <summary>For one piece of work. To be disposed of after it.</summary>
    public AccountsDb Open() => options.Database switch
    {
        DatabaseKind.PostgreSql => new PostgresAccounts(new DbContextOptionsBuilder<PostgresAccounts>().UseNpgsql(options.Connection).Options),
        _ => new SqliteAccounts(new DbContextOptionsBuilder<SqliteAccounts>().UseSqlite(new SqliteConnectionStringBuilder { DataSource = File }.ToString()).Options),
    };

    /// <summary>Makes the tables, or brings those of an older version up to date.</summary>
    public async Task PrepareAsync(CancellationToken cancellation)
    {
        Directory.CreateDirectory(folders.Data);
        await using var db = Open();
        await db.Database.MigrateAsync(cancellation);
    }

    /// <summary>
    /// Whoever looks first and then writes takes this, such as to give a name away that is still free. This program is the only one that
    /// writes, so that is enough. The tables refuse a second one all the same.
    /// </summary>
    public async Task<IDisposable> ChangeAsync(CancellationToken cancellation)
    {
        await _oneChange.WaitAsync(cancellation);
        return new Change(_oneChange);
    }

    /// <summary>A whole copy, although the server goes on writing. Only for SQLite.</summary>
    public async Task CopyAsync(string path, CancellationToken cancellation)
    {
        await using var db = Open();
        await db.Database.ExecuteSqlAsync($"VACUUM INTO {path}", cancellation);
    }

    private sealed class Change(SemaphoreSlim taken) : IDisposable
    {
        public void Dispose() => taken.Release();
    }
}
