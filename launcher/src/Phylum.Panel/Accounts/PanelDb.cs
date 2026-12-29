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
    public PanelRole Role { get; init; }

    /// <summary>Which of the phone's codes was the last one, counted in half minutes. None works twice.</summary>
    public long LastPhoneStep { get; set; }

    public DateTime? LastSignInAt { get; set; }
}

/// <summary>What somebody may do. The first is the one with the fewest rights, so that whatever is forgotten gives none.</summary>
internal enum PanelRole
{
    /// <summary>Starts and stops the server, reads its logs and gives it orders.</summary>
    Moderator,

    /// <summary>All of that, the settings, and who may sign in.</summary>
    Admin,
}

/// <summary>A link that is still open. When it is used, it is deleted.</summary>
internal sealed class Invitation
{
    public long Id { get; init; }

    /// <summary>Of its code. Whoever reads this database cannot make an account with that.</summary>
    [MaxLength(64)]
    public required string Hash { get; init; }

    /// <summary>Whom it is for, in the admin's words.</summary>
    [MaxLength(64)]
    public required string Note { get; init; }

    [MaxLength(64)]
    public required string MadeBy { get; init; }

    public DateTime EndsAt { get; init; }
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

/// <summary>Something that the panel itself remembers.</summary>
internal sealed class PanelOption
{
    [Key, MaxLength(64)]
    public required string Name { get; init; }

    [MaxLength(1000)]
    public required string Value { get; set; }
}

internal sealed class PanelDb(DbContextOptions<PanelDb> options) : IdentityUserContext<PanelUser>(options)
{
    public DbSet<DiaryEntry> Diary => Set<DiaryEntry>();

    public DbSet<PanelOption> Options => Set<PanelOption>();

    public DbSet<Invitation> Invitations => Set<Invitation>();

    protected override void OnModelCreating(ModelBuilder builder)
    {
        base.OnModelCreating(builder);
        builder.Entity<Invitation>().HasIndex(one => one.Hash).IsUnique();
    }

    protected override void ConfigureConventions(ModelConfigurationBuilder conventions)
    {
        base.ConfigureConventions(conventions);
        conventions.Properties<DateTime>().HaveConversion<AsUtc>();
    }

    /// <summary>SQLite forgets that a time is UTC.</summary>
    private sealed class AsUtc() : ValueConverter<DateTime, DateTime>(time => time, time => DateTime.SpecifyKind(time, DateTimeKind.Utc));
}

/// <summary>Only for <c>dotnet ef</c>.</summary>
internal sealed class PanelDbFactory : IDesignTimeDbContextFactory<PanelDb>
{
    public PanelDb CreateDbContext(string[] args) => new(new DbContextOptionsBuilder<PanelDb>().UseSqlite("Data Source=:memory:").Options);
}
