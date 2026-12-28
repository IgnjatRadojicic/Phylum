using Microsoft.EntityFrameworkCore;
using Microsoft.EntityFrameworkCore.Metadata.Builders;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Server.Accounts;

/// <summary>One player on this server. What they have won is not here but in the game server's files, under <see cref="Save"/>.</summary>
internal sealed class Account
{
    public int Id { get; init; }

    public required string Name { get; set; }

    /// <summary>The name in capitals: two that differ only in case are the same one.</summary>
    public required string NameKey { get; set; }

    /// <summary>The fingerprint of the key that they prove when they come. Another one after they got their account back.</summary>
    public required string Key { get; set; }

    public required string Save { get; init; }

    /// <summary>Null until they have a code and have said so.</summary>
    public string? RecoveryHash { get; set; }

    /// <summary>One that was sent and perhaps never seen. It works too, but does not keep them from getting another.</summary>
    public string? SentRecoveryHash { get; set; }

    /// <summary>The one that brought them to their key of now. If the answer was lost on its way, they come with it again.</summary>
    public string? UsedRecoveryHash { get; set; }

    /// <summary>Whether they are on the whitelist.</summary>
    public bool IsAllowed { get; set; }

    public required DateTime CreatedAt { get; init; }

    public required DateTime LastSeenAt { get; set; }

    /// <summary>Until when they write nothing in the chat. Null: they may.</summary>
    public DateTime? MutedUntil { get; set; }

    public List<Ban> Bans { get; } = [];

    public static string KeyOf(ProfileName name) => name.Value.ToUpperInvariant();
}

/// <summary>Stays here after it has ended, so that the admin sees what was before.</summary>
internal sealed class Ban
{
    public const int LongestReason = 200;

    public int Id { get; init; }

    public int AccountId { get; init; }

    public Account Account { get; init; } = null!;

    public required string Reason { get; init; }

    public required DateTime From { get; init; }

    /// <summary>Null: for ever.</summary>
    public DateTime? Until { get; init; }

    /// <summary>When an admin took it back.</summary>
    public DateTime? LiftedAt { get; set; }
}

/// <summary>A code that lets one player onto the whitelist. Only its hash: whoever reads the database cannot use it.</summary>
internal sealed class Invite
{
    public int Id { get; init; }

    public required string SecretHash { get; init; }

    public required DateTime CreatedAt { get; init; }

    public required DateTime ExpiresAt { get; init; }

    public int? UsedById { get; private set; }

    public Account? UsedBy { get; set; }

    public DateTime? UsedAt { get; set; }
}

/// <summary>Somebody who is not on the whitelist and wants to join.</summary>
internal sealed class Request
{
    public int Id { get; init; }

    public required string Key { get; init; }

    public required string Name { get; set; }

    /// <inheritdoc cref="Account.NameKey"/>
    public required string NameKey { get; set; }

    public required DateTime AskedAt { get; set; }
}

internal sealed class AccountTable : IEntityTypeConfiguration<Account>
{
    public const int KeyLength = 32, HashLength = 64;

    public void Configure(EntityTypeBuilder<Account> table)
    {
        table.Property(one => one.Name).HasMaxLength(ProfileName.MaxLength);
        table.Property(one => one.NameKey).HasMaxLength(ProfileName.MaxLength);
        table.Property(one => one.Key).HasMaxLength(KeyLength);
        table.Property(one => one.Save).HasMaxLength(100);
        table.Property(one => one.RecoveryHash).HasMaxLength(HashLength);
        table.HasIndex(one => one.NameKey).IsUnique();
        table.HasIndex(one => one.Key).IsUnique();
        table.HasIndex(one => one.Save).IsUnique();
        table.Property(one => one.SentRecoveryHash).HasMaxLength(HashLength);
        table.Property(one => one.UsedRecoveryHash).HasMaxLength(HashLength);
        table.HasIndex(one => one.RecoveryHash).IsUnique();
        table.HasIndex(one => one.SentRecoveryHash).IsUnique();
    }
}

internal sealed class BanTable : IEntityTypeConfiguration<Ban>
{
    public void Configure(EntityTypeBuilder<Ban> table) => table.Property(one => one.Reason).HasMaxLength(Ban.LongestReason);
}

internal sealed class InviteTable : IEntityTypeConfiguration<Invite>
{
    public void Configure(EntityTypeBuilder<Invite> table)
    {
        table.Property(one => one.SecretHash).HasMaxLength(AccountTable.HashLength);
        table.HasIndex(one => one.SecretHash).IsUnique();
        table.HasOne(one => one.UsedBy).WithMany().HasForeignKey(one => one.UsedById).OnDelete(DeleteBehavior.SetNull);
    }
}

internal sealed class RequestTable : IEntityTypeConfiguration<Request>
{
    public void Configure(EntityTypeBuilder<Request> table)
    {
        table.Property(one => one.Key).HasMaxLength(AccountTable.KeyLength);
        table.Property(one => one.Name).HasMaxLength(ProfileName.MaxLength);
        table.Property(one => one.NameKey).HasMaxLength(ProfileName.MaxLength);
        table.HasIndex(one => one.Key).IsUnique();
        table.HasIndex(one => one.NameKey);
    }
}
