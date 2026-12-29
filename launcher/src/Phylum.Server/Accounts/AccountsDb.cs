using Microsoft.EntityFrameworkCore;
using Microsoft.EntityFrameworkCore.Design;
using Microsoft.EntityFrameworkCore.Storage.ValueConversion;

namespace Phylum.Server.Accounts;

/// <summary>Who plays here. The same tables in both databases, but each has its own migrations: their column types differ.</summary>
internal abstract class AccountsDb(DbContextOptions options) : DbContext(options)
{
    public DbSet<Account> Accounts => Set<Account>();

    public DbSet<Ban> Bans => Set<Ban>();

    public DbSet<HistoryEntry> History => Set<HistoryEntry>();

    public DbSet<Visit> Visits => Set<Visit>();

    public DbSet<PlayerChange> Changes => Set<PlayerChange>();

    public DbSet<Invite> Invites => Set<Invite>();

    public DbSet<Request> Requests => Set<Request>();

    protected override void OnModelCreating(ModelBuilder modelBuilder) => modelBuilder.ApplyConfigurationsFromAssembly(typeof(AccountsDb).Assembly);

    protected override void ConfigureConventions(ModelConfigurationBuilder configurationBuilder) => configurationBuilder.Properties<DateTime>().HaveConversion<Utc>();

    /// <summary>SQLite gives a time back without saying where it holds, and PostgreSQL takes none like that.</summary>
    private sealed class Utc() : ValueConverter<DateTime, DateTime>(time => time.ToUniversalTime(), time => DateTime.SpecifyKind(time, DateTimeKind.Utc));
}

internal sealed class SqliteAccounts(DbContextOptions<SqliteAccounts> options) : AccountsDb(options);

internal sealed class PostgresAccounts(DbContextOptions<PostgresAccounts> options) : AccountsDb(options);

/// <summary>Only for <c>dotnet ef</c>, which writes the migrations. It connects to nothing.</summary>
internal sealed class SqliteDesign : IDesignTimeDbContextFactory<SqliteAccounts>
{
    public SqliteAccounts CreateDbContext(string[] args) => new(new DbContextOptionsBuilder<SqliteAccounts>().UseSqlite("Data Source=design.db").Options);
}

/// <inheritdoc cref="SqliteDesign"/>
internal sealed class PostgresDesign : IDesignTimeDbContextFactory<PostgresAccounts>
{
    public PostgresAccounts CreateDbContext(string[] args) => new(new DbContextOptionsBuilder<PostgresAccounts>().UseNpgsql("Host=localhost").Options);
}
