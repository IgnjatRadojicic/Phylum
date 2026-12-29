using Microsoft.EntityFrameworkCore;
using Microsoft.EntityFrameworkCore.Metadata.Builders;
using Phylum.Fleets;
using Phylum.Launcher.Application.Playing;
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

    /// <summary>Until when they may not come back, after they were sent home. Null: they may.</summary>
    public DateTime? AwayUntil { get; set; }

    /// <summary>Here in all, on the ship as well. The single visits are deleted after a while.</summary>
    public long OnlineSeconds { get; set; }

    public List<Ban> Bans { get; } = [];

    public List<HistoryEntry> History { get; } = [];

    /// <summary>Null until they have a save.</summary>
    public Numbers? Numbers { get; set; }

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

internal enum HistoryKind
{
    Kicked,
    Muted,
    Unmuted,
    Banned,
    Unbanned,
    Allowed,
    TakenOff,
    Restored,
    NewCode,

    /// <summary>Somebody wrote something down about them.</summary>
    Note,

    /// <summary>They got a hero from an admin.</summary>
    Unlocked,

    /// <summary>An admin took a hero from them.</summary>
    Locked,

    /// <summary>They got an item or a hero pick from an admin.</summary>
    Granted,

    /// <summary>An admin took an item from them.</summary>
    Taken,
}

/// <summary>What was done about a player, and by whom. Nothing here is changed any more.</summary>
internal sealed class HistoryEntry
{
    public const int LongestText = 200, LongestName = 64;

    public static string CutName(string by) => by.Length <= LongestName ? by : by[..LongestName];

    public long Id { get; init; }

    public int AccountId { get; init; }

    public required DateTime At { get; init; }

    public required HistoryKind Kind { get; init; }

    /// <summary>Who did it, as they are called in the panel.</summary>
    public required string By { get; init; }

    /// <summary>The reason, or the note.</summary>
    public string? Text { get; init; }

    /// <summary>How long it holds. Null: for ever, or it does not end.</summary>
    public DateTime? Until { get; init; }
}

internal enum ChangeState
{
    /// <summary>Not known to be done.</summary>
    Waiting,
    Done,
    Refused,
    Withdrawn,
}

/// <summary>Something that the host gives to a player or takes from them. It stays here once it is done.</summary>
internal sealed class PlayerChange
{
    public const int LongestName = 100;

    public long Id { get; init; }

    public int AccountId { get; init; }

    public Account Account { get; init; } = null!;

    /// <inheritdoc cref="AccountChange"/>
    public required string Number { get; init; }

    public required ChangeKind Kind { get; init; }

    public required long What { get; init; }

    public required int Level { get; init; }

    public required int Rarity { get; init; }

    /// <summary>What the player reads.</summary>
    public required string Text { get; init; }

    /// <summary>What the hero or item is called.</summary>
    public required string Name { get; init; }

    public required string By { get; init; }

    public required DateTime AskedAt { get; init; }

    public ChangeState State { get; set; }

    /// <summary>What the game server said. Null while it waits.</summary>
    public ChangeAnswer? Answer { get; set; }

    public DateTime? SettledAt { get; set; }
}

/// <summary>From when until when somebody was here.</summary>
internal sealed class Visit
{
    public long Id { get; init; }

    public int AccountId { get; init; }

    public required string Fleet { get; init; }

    public required DateTime From { get; init; }

    /// <summary>When they were last seen, as long as they are here.</summary>
    public required DateTime Until { get; set; }
}

/// <summary>A copy of what is in somebody's save, to sort and to show it.</summary>
internal sealed class Numbers
{
    public int AccountId { get; init; }

    public DateTime TakenAt { get; private set; }

    public int Level { get; private set; }

    public long Experience { get; private set; }

    public long Dna { get; private set; }

    public int Heroes { get; private set; }

    public int LevelsFinished { get; private set; }

    public long Seconds { get; private set; }

    public long Deaths { get; private set; }

    public long Minions { get; private set; }

    public long Lieutenants { get; private set; }

    public long Bosses { get; private set; }

    public long DamageDealt { get; private set; }

    public long DamageTaken { get; private set; }

    public long Healing { get; private set; }

    public long PvpSeconds { get; private set; }

    public long Wins { get; private set; }

    public long Losses { get; private set; }

    public long PlayerKills { get; private set; }

    public long PvpDeaths { get; private set; }

    /// <summary>The first one of their squad, by name. Their picture in the panel.</summary>
    public string? Hero { get; private set; }

    public void Take(SaveNumbers from, DateTime now)
    {
        (TakenAt, Level, Experience, Dna, Heroes, LevelsFinished) = (now, from.Level, from.Experience, from.Dna, from.Heroes, from.LevelsFinished);
        (Seconds, Deaths, Minions, Lieutenants, Bosses) = (from.Seconds, from.Deaths, from.Minions, from.Lieutenants, from.Bosses);
        (DamageDealt, DamageTaken, Healing) = (from.DamageDealt, from.DamageTaken, from.Healing);
        (PvpSeconds, Wins, Losses, PlayerKills, PvpDeaths) = (from.PvpSeconds, from.Wins, from.Losses, from.PlayerKills, from.PvpDeaths);
        Hero = from.Hero;
    }

    public PlayerNumbers ToView() => new(Level, Experience, Dna, Heroes, LevelsFinished, Seconds, Deaths, Minions, Lieutenants, Bosses, DamageDealt, DamageTaken, Healing, PvpSeconds, Wins, Losses, PlayerKills, PvpDeaths);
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

internal sealed class HistoryTable : IEntityTypeConfiguration<HistoryEntry>
{
    public void Configure(EntityTypeBuilder<HistoryEntry> table)
    {
        table.ToTable("History");
        table.Property(one => one.Kind).HasConversion<string>().HasMaxLength(20);
        table.Property(one => one.By).HasMaxLength(HistoryEntry.LongestName);
        table.Property(one => one.Text).HasMaxLength(HistoryEntry.LongestText);
        table.HasOne<Account>().WithMany(one => one.History).HasForeignKey(one => one.AccountId);
        table.HasIndex(one => new { one.Kind, one.At });
    }
}

internal sealed class ChangeTable : IEntityTypeConfiguration<PlayerChange>
{
    public void Configure(EntityTypeBuilder<PlayerChange> table)
    {
        table.ToTable("Changes");
        table.Property(one => one.Number).HasMaxLength(AccountChange.NumberLength);
        table.Property(one => one.Kind).HasConversion<string>().HasMaxLength(20);
        table.Property(one => one.State).HasConversion<string>().HasMaxLength(20);
        table.Property(one => one.Answer).HasConversion<string>().HasMaxLength(20);
        table.Property(one => one.Text).HasMaxLength(HistoryEntry.LongestText);
        table.Property(one => one.Name).HasMaxLength(PlayerChange.LongestName);
        table.Property(one => one.By).HasMaxLength(HistoryEntry.LongestName);
        table.HasOne(one => one.Account).WithMany().HasForeignKey(one => one.AccountId);
        table.HasIndex(one => one.Number).IsUnique();
        table.HasIndex(one => new { one.State, one.AccountId });
    }
}

internal sealed class VisitTable : IEntityTypeConfiguration<Visit>
{
    public void Configure(EntityTypeBuilder<Visit> table)
    {
        table.Property(one => one.Fleet).HasMaxLength(64);
        table.HasOne<Account>().WithMany().HasForeignKey(one => one.AccountId);
        table.HasIndex(one => one.Until);
    }
}

internal sealed class NumbersTable : IEntityTypeConfiguration<Numbers>
{
    public void Configure(EntityTypeBuilder<Numbers> table)
    {
        table.HasKey(one => one.AccountId);
        table.Property(one => one.Hero).HasMaxLength(SaveBelongings.LongestName);
        table.HasOne<Account>().WithOne(one => one.Numbers).HasForeignKey<Numbers>(one => one.AccountId);
    }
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
