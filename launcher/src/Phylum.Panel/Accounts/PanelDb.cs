using System.ComponentModel.DataAnnotations;
using Microsoft.AspNetCore.Identity;
using Microsoft.AspNetCore.Identity.EntityFrameworkCore;
using Microsoft.EntityFrameworkCore;
using Microsoft.EntityFrameworkCore.Design;
using Microsoft.EntityFrameworkCore.Storage.ValueConversion;

namespace Phylum.Panel.Accounts;

/// <summary>Somebody who may sign in to the panel. They have nothing to do with the players' accounts, which this program never sees.</summary>
internal sealed class PanelUser : IdentityUser
{
}

/// <summary>Who did what, for good: there is no way here to change or delete one.</summary>
internal sealed class DiaryEntry
{
    public long Id { get; init; }

    public DateTime At { get; init; }

    [MaxLength(64)]
    public required string Who { get; init; }

    [MaxLength(300)]
    public required string What { get; init; }
}

internal sealed class PanelDb(DbContextOptions<PanelDb> options) : IdentityUserContext<PanelUser>(options)
{
    public DbSet<DiaryEntry> Diary => Set<DiaryEntry>();

    protected override void OnModelCreating(ModelBuilder builder)
    {
        base.OnModelCreating(builder);
        // SQLite forgets that a time is UTC
        builder.Entity<DiaryEntry>().Property(entry => entry.At).HasConversion(new ValueConverter<DateTime, DateTime>(time => time, time => DateTime.SpecifyKind(time, DateTimeKind.Utc)));
    }
}

/// <summary>Only for <c>dotnet ef</c>.</summary>
internal sealed class PanelDbFactory : IDesignTimeDbContextFactory<PanelDb>
{
    public PanelDb CreateDbContext(string[] args) => new(new DbContextOptionsBuilder<PanelDb>().UseSqlite("Data Source=:memory:").Options);
}
