using System.Net;
using Microsoft.EntityFrameworkCore;
using Phylum.Launcher.Application.Friends;
using Phylum.Launcher.Domain.Friends;
using Phylum.Launcher.Domain.Profiles;
using Phylum.Launcher.Domain.Servers;
using Phylum.Launcher.Infrastructure;
using Phylum.Server.Accounts;

namespace Phylum.Server.Tests;

/// <summary>Against SQLite, and against PostgreSQL as well if PHYLUM_TEST_POSTGRES says how to reach one. Its database is emptied by each test.</summary>
public sealed partial class AccountTests : IDisposable
{
    private readonly string _root = Directory.CreateTempSubdirectory("phylum-accounts-").FullName;
    private readonly HandClock _clock = new();
    private AccountStore _store = null!;
    private AccountEntry _entry = null!;
    private AccountAdmin _admin = null!;

    private static string? Postgres => Environment.GetEnvironmentVariable("PHYLUM_TEST_POSTGRES");

    public static TheoryData<string> Databases => Postgres is null ? ["Sqlite"] : ["Sqlite", "PostgreSql"];

    public void Dispose()
    {
        _store?.Dispose();
        Microsoft.Data.Sqlite.SqliteConnection.ClearAllPools();
        Directory.Delete(_root, recursive: true);
    }

    private async Task OpenAsync(string database, EntryKind entry)
    {
        var options = new ServerOptions { Database = Enum.Parse<DatabaseKind>(database), Connection = Postgres, Entry = entry };
        _store = new AccountStore(new LauncherFolders(_root, Path.Combine(_root, "server"), _root), options);
        await _store.PrepareAsync(default);
        await using (var db = _store.Open())
        {
            await db.Invites.ExecuteDeleteAsync();
            await db.Requests.ExecuteDeleteAsync();
            await db.Accounts.ExecuteDeleteAsync();
        }
        (_entry, _admin) = (new AccountEntry(_store, options, new NewcomerLimit(_clock), _clock), new AccountAdmin(_store, _clock));
    }

    private static ProfileName Name(string text) => ProfileName.TryCreate(text, out var name) ? name : throw new InvalidOperationException(text);

    private static KeyFingerprint NewKey() => KeyFingerprint.Of(ProfileKey.New().PublicKey.Span);

    private Task<Admission> ComeAsync(string name, KeyFingerprint key, Invitation? code = null, RecoveryCode? recovery = null, string from = "203.0.113.7") =>
        _entry.AskAsync(new Caller(new Visitor(key, Name(name), null), code?.Secret.ToArray() ?? [], recovery?.Hash, IPAddress.Parse(from)), default);

    private async Task<Invitation> InviteAsync()
    {
        var code = Invitation.Create([new IPEndPoint(IPAddress.Loopback, 42200)], NewKey(), _clock.Now.AddHours(24));
        await _entry.ExpectAsync(code, default);
        return code;
    }

    private static void AssertRefused(Refusal why, Admission admission) => Assert.Equal(why, Assert.IsType<Admission.Refused>(admission).Why);

    private static Admission.Welcome AssertIn(Admission admission) => Assert.IsType<Admission.Welcome>(admission);

    [Theory, MemberData(nameof(Databases))]
    public async Task On_a_public_server_everybody_gets_an_account_and_keeps_it(string database)
    {
        await OpenAsync(database, EntryKind.Public);
        var ana = NewKey();

        var first = AssertIn(await ComeAsync("Ana", ana));
        var again = AssertIn(await ComeAsync("Another Name", ana));

        Assert.True(first is { StaysHere: true, NeedsRecoveryCode: true, Name.Value: "Ana" });
        Assert.Equal((first.Account, "Ana"), (again.Account, again.Name!.Value));
        Assert.True(await _entry.IsWelcomeAsync(ana, default));
        Assert.False(await _entry.IsWelcomeAsync(NewKey(), default));
    }

    [Theory, MemberData(nameof(Databases))]
    public async Task The_first_to_have_a_name_owns_it(string database)
    {
        await OpenAsync(database, EntryKind.Public);
        AssertIn(await ComeAsync("Silver Gecko", NewKey()));

        AssertRefused(Refusal.NameTaken, await ComeAsync("silver gecko", NewKey()));
        AssertIn(await ComeAsync("Silver Geckos", NewKey()));
    }

    [Theory, MemberData(nameof(Databases))]
    public async Task Many_with_one_name_at_the_same_moment_make_one_account(string database)
    {
        await OpenAsync(database, EntryKind.Public);

        var all = await Task.WhenAll(Enumerable.Range(0, 20).Select(i => Task.Run(() => ComeAsync("Ana", NewKey(), from: $"203.0.113.{i}"))));

        Assert.Single(all, one => one is Admission.Welcome);
    }

    [Theory, MemberData(nameof(Databases))]
    public async Task From_one_home_come_only_so_many_new_players(string database)
    {
        await OpenAsync(database, EntryKind.Public);
        var first = NewKey();
        AssertIn(await ComeAsync("One", first));
        AssertIn(await ComeAsync("Two", NewKey()));
        AssertIn(await ComeAsync("Three", NewKey()));

        AssertRefused(Refusal.TooManyNew, await ComeAsync("Four", NewKey()));
        AssertIn(await ComeAsync("One", first));  // Known here, so not new
        AssertIn(await ComeAsync("Four", NewKey(), from: "203.0.113.8"));
        AssertIn(await ComeAsync("Five", NewKey(), await InviteAsync()));  // The admin wants this one
        _clock.Now += TimeSpan.FromHours(25);
        AssertIn(await ComeAsync("Six", NewKey()));
    }

    [Theory, MemberData(nameof(Databases))]
    public async Task The_whitelist_keeps_strangers_out_until_the_admin_says_yes(string database)
    {
        await OpenAsync(database, EntryKind.Whitelist);
        var ana = NewKey();

        AssertRefused(Refusal.NotOnList, await ComeAsync("Ana", ana));
        AssertRefused(Refusal.NotOnList, await ComeAsync("Ana", ana));  // Asked twice, waits once
        Assert.Equal("Ana", Assert.Single(await _admin.WaitingAsync(default)).Name);
        Assert.False(await _entry.IsWelcomeAsync(ana, default));

        Assert.Equal(new Allowed(AllowResult.Done, "Ana"), await _admin.AllowAsync("ana", Giver.Console, default));

        Assert.Empty(await _admin.WaitingAsync(default));
        Assert.True(await _entry.IsWelcomeAsync(ana, default));
        AssertIn(await ComeAsync("Ana", ana));
        AssertRefused(Refusal.NotOnList, await ComeAsync("Ana", NewKey()));  // Her name alone opens nothing

        Assert.Equal(ana, await _admin.TakeOffAsync("Ana", Giver.Console, default));
        Assert.False(await _entry.IsWelcomeAsync(ana, default));
        AssertRefused(Refusal.NotOnList, await ComeAsync("Ana", ana));
    }

    [Theory, MemberData(nameof(Databases))]
    public async Task Somebody_who_only_calls_themselves_the_same_is_not_let_in_by_mistake(string database)
    {
        await OpenAsync(database, EntryKind.Whitelist);
        var (ana, liar) = (NewKey(), NewKey());
        AssertIn(await ComeAsync("Ana", ana, await InviteAsync()));
        await _admin.TakeOffAsync("Ana", Giver.Console, default);
        AssertRefused(Refusal.NotOnList, await ComeAsync("Ana", liar, from: "198.51.100.1"));

        // "Ana" may mean her or the one who waits
        Assert.Equal(AllowResult.SeveralHaveThisName, (await _admin.AllowAsync("Ana", Giver.Console, default)).Result);
        Assert.False(await _entry.IsWelcomeAsync(liar, default));

        // By the number it is clear, and the name stays hers
        var number = Assert.Single(await _admin.WaitingAsync(default)).Number;
        Assert.Equal(new Allowed(AllowResult.Done, "Ana-2"), await _admin.AllowAsync($"@{number}", Giver.Console, default));
        Assert.Equal(AllowResult.Unknown, (await _admin.AllowAsync("Nobody", Giver.Console, default)).Result);
    }

    [Theory, MemberData(nameof(Databases))]
    public async Task A_code_puts_one_player_on_the_whitelist(string database)
    {
        await OpenAsync(database, EntryKind.Whitelist);
        var (code, ana) = (await InviteAsync(), NewKey());

        AssertIn(await ComeAsync("Ana", ana, code));

        AssertRefused(Refusal.OldCode, await ComeAsync("Bo", NewKey(), code));
        AssertIn(await ComeAsync("Ana", ana, code));  // As the launcher does it when she comes again
        AssertIn(await ComeAsync("Ana", ana));
        var late = await InviteAsync();
        _clock.Now += TimeSpan.FromHours(25);
        AssertRefused(Refusal.OldCode, await ComeAsync("Cy", NewKey(), late));
    }

    [Theory, MemberData(nameof(Databases))]
    public async Task A_taken_name_does_not_use_up_the_code(string database)
    {
        await OpenAsync(database, EntryKind.Whitelist);
        AssertIn(await ComeAsync("Ana", NewKey(), await InviteAsync()));
        var (code, bo) = (await InviteAsync(), NewKey());

        AssertRefused(Refusal.NameTaken, await ComeAsync("Ana", bo, code));
        AssertIn(await ComeAsync("Bo", bo, code));
    }

    [Theory, MemberData(nameof(Databases))]
    public async Task A_ban_holds_until_it_ends_or_is_taken_back(string database)
    {
        await OpenAsync(database, EntryKind.Public);
        var ana = NewKey();
        AssertIn(await ComeAsync("Ana", ana));

        Assert.Equal(ana, await _admin.BanAsync("ana", TimeSpan.FromDays(7), "insults", Giver.Console, default));

        var refused = Assert.IsType<Admission.Refused>(await ComeAsync("Ana", ana, await InviteAsync()));  // Not with a code either
        Assert.Equal((Refusal.Banned, "insults", _clock.Now.AddDays(7)), (refused.Why, refused.Text, refused.Until));
        Assert.False(await _entry.IsWelcomeAsync(ana, default));
        Assert.NotNull(Assert.Single(await _admin.PlayersAsync(default)).Ban);
        _clock.Now += TimeSpan.FromDays(7.1);
        AssertIn(await ComeAsync("Ana", ana));

        await _admin.BanAsync("Ana", TimeSpan.FromDays(1), "short", Giver.Console, default);
        await _admin.BanAsync("Ana", null, "for good", Giver.Console, default);
        refused = Assert.IsType<Admission.Refused>(await ComeAsync("Ana", ana));
        Assert.Equal(("for good", null), (refused.Text, refused.Until));  // The longer one counts
        await _admin.UnbanAsync("Ana", Giver.Console, default);
        AssertIn(await ComeAsync("Ana", ana));
        Assert.Null(await _admin.BanAsync("Nobody", null, "", Giver.Console, default));
    }

    private async Task<RecoveryCode> GetCodeAsync(KeyFingerprint key)
    {
        var code = await _entry.NewRecoveryCodeAsync(key, default);
        await _entry.ConfirmRecoveryCodeAsync(key, default);
        return code!;
    }

    [Theory, MemberData(nameof(Databases))]
    public async Task Whoever_lost_their_key_gets_the_account_back_once(string database)
    {
        await OpenAsync(database, EntryKind.Whitelist);
        var (before, after) = (NewKey(), NewKey());
        var account = AssertIn(await ComeAsync("Ana", before, await InviteAsync())).Account;
        var code = await GetCodeAsync(before);
        Assert.False(AssertIn(await ComeAsync("Ana", before)).NeedsRecoveryCode);

        AssertRefused(Refusal.WrongRecoveryCode, await ComeAsync("Ana", after, recovery: RecoveryCode.New()));
        var back = AssertIn(await ComeAsync("New Computer", after, recovery: code));

        Assert.Equal((account, "Ana", true), (back.Account, back.Name!.Value, back.NeedsRecoveryCode));
        Assert.False(await _entry.IsWelcomeAsync(before, default));  // Whoever has the lost key now has nothing
        AssertRefused(Refusal.WrongRecoveryCode, await ComeAsync("Ana", NewKey(), recovery: code));
        AssertRefused(Refusal.HasAccount, await ComeAsync("Ana", after, recovery: RecoveryCode.New()));
        Assert.Null(await _entry.NewRecoveryCodeAsync(NewKey(), default));
    }

    [Theory, MemberData(nameof(Databases))]
    public async Task If_the_answer_is_lost_the_same_code_works_again_with_the_same_key(string database)
    {
        await OpenAsync(database, EntryKind.Public);
        var (before, after) = (NewKey(), NewKey());
        AssertIn(await ComeAsync("Ana", before));
        var code = await GetCodeAsync(before);
        AssertIn(await ComeAsync("Ana", after, recovery: code));

        AssertIn(await ComeAsync("Ana", after, recovery: code));
    }

    [Theory, MemberData(nameof(Databases))]
    public async Task A_recovery_code_that_nobody_saw_is_made_again_but_a_known_one_is_safe(string database)
    {
        await OpenAsync(database, EntryKind.Public);
        var ana = NewKey();
        AssertIn(await ComeAsync("Ana", ana));
        var lost = await _entry.NewRecoveryCodeAsync(ana, default);
        Assert.True(AssertIn(await ComeAsync("Ana", ana)).NeedsRecoveryCode);

        var code = await GetCodeAsync(ana);

        Assert.Null(await _entry.NewRecoveryCodeAsync(ana, default));  // Else a thief of the key could make hers useless
        AssertRefused(Refusal.WrongRecoveryCode, await ComeAsync("Ana", NewKey(), recovery: lost));
        Assert.Equal(ana, await _admin.RenewRecoveryCodeAsync("Ana", Giver.Console, default));
        Assert.True(AssertIn(await ComeAsync("Ana", ana)).NeedsRecoveryCode);
        AssertRefused(Refusal.WrongRecoveryCode, await ComeAsync("Ana", NewKey(), recovery: code));
    }

    [Theory, MemberData(nameof(Databases))]
    public async Task Who_was_taken_off_the_list_cannot_ask_as_somebody_else(string database)
    {
        await OpenAsync(database, EntryKind.Whitelist);
        var bo = NewKey();
        AssertIn(await ComeAsync("Bo", bo, await InviteAsync()));
        await _admin.TakeOffAsync("Bo", Giver.Console, default);

        AssertRefused(Refusal.NotOnList, await ComeAsync("Ana", bo));

        var waiting = Assert.Single(await _admin.WaitingAsync(default));
        Assert.Equal(("Bo", true, AccountKey.Of(bo)[..4]), (waiting.Name, waiting.IsKnown, waiting.KeyStart));
        Assert.Equal(AllowResult.Unknown, (await _admin.AllowAsync("Ana", Giver.Console, default)).Result);
    }

    [Theory, MemberData(nameof(Databases))]
    public async Task A_code_that_was_brought_along_does_not_undo_a_removal(string database)
    {
        await OpenAsync(database, EntryKind.Whitelist);
        var (bo, second) = (NewKey(), await InviteAsync());
        AssertIn(await ComeAsync("Bo", bo, await InviteAsync()));
        AssertIn(await ComeAsync("Bo", bo, second));
        await _admin.TakeOffAsync("Bo", Giver.Console, default);

        AssertRefused(Refusal.OldCode, await ComeAsync("Bo", bo, second));
    }

    [Theory, MemberData(nameof(Databases))]
    public async Task Few_homes_cannot_keep_others_from_asking(string database)
    {
        await OpenAsync(database, EntryKind.Whitelist);
        for (var i = 0; i < NewcomerLimit.MostInAll + 5; ++i)
        {
            AssertRefused(Refusal.NotOnList, await ComeAsync($"Spam {i}", NewKey(), from: $"198.51.{i / 200}.{i % 200}"));
        }

        AssertRefused(Refusal.NotOnList, await ComeAsync("Ana", NewKey()));
        Assert.Equal("Ana", (await _admin.WaitingAsync(default))[0].Name);
    }

    [Theory, MemberData(nameof(Databases))]
    public async Task A_recovery_code_does_not_lead_around_a_ban(string database)
    {
        await OpenAsync(database, EntryKind.Public);
        var ana = NewKey();
        AssertIn(await ComeAsync("Ana", ana));
        var code = await GetCodeAsync(ana);
        await _admin.BanAsync("Ana", null, "cheats", Giver.Console, default);

        AssertRefused(Refusal.Banned, await ComeAsync("Ana", NewKey(), recovery: code));
    }

    [Theory, MemberData(nameof(Databases))]
    public async Task One_alone_cannot_fill_the_list_of_those_who_wait(string database)
    {
        await OpenAsync(database, EntryKind.Whitelist);
        for (var i = 0; i < 10; ++i)
        {
            // Whoever is not noted must not believe that they are
            AssertRefused(i < NewcomerLimit.MostFromOne ? Refusal.NotOnList : Refusal.TooManyNew, await ComeAsync($"Spam {i}", NewKey()));
        }

        Assert.Equal(NewcomerLimit.MostFromOne, (await _admin.WaitingAsync(default)).Count);
    }

    [Fact]
    public async Task No_secret_is_in_the_database()
    {
        await OpenAsync("Sqlite", EntryKind.Whitelist);
        var (code, ana) = (await InviteAsync(), NewKey());
        AssertIn(await ComeAsync("Ana", ana, code));
        var recovery = await GetCodeAsync(ana);

        await using var db = _store.Open();
        Assert.Equal(recovery.Hash, (await db.Accounts.SingleAsync()).RecoveryHash);
        var hash = (await db.Invites.SingleAsync()).SecretHash;
        Assert.DoesNotContain(Convert.ToHexStringLower(code.Secret), hash, StringComparison.Ordinal);
        Assert.Equal(64, hash.Length);
    }

    [Theory]
    [InlineData("2001:db8:1:2::1", "2001:db8:1:2:ffff::9", false)]
    [InlineData("2001:db8:1:2::1", "2001:db8:1:3::1", true)]
    [InlineData("::ffff:203.0.113.7", "203.0.113.7", false)]
    public void A_home_counts_as_one_with_IPv6_too(string first, string second, bool isOther)
    {
        var limit = new NewcomerLimit(_clock);
        for (var i = 0; i < NewcomerLimit.MostFromOne; ++i)
        {
            Assert.Equal(Newcomer.Fine, limit.TakeAccount(IPAddress.Parse(first)));
        }

        Assert.Equal(isOther ? Newcomer.Fine : Newcomer.TooManyFromThere, limit.TakeAccount(IPAddress.Parse(second)));
        Assert.Equal(Newcomer.Fine, limit.TakeRequest(IPAddress.Parse(first)));  // Counted apart
    }

    [Fact]
    public void When_very_many_come_from_everywhere_the_answer_says_so()
    {
        var limit = new NewcomerLimit(_clock);
        for (var i = 0; i < NewcomerLimit.MostInAll; ++i)
        {
            Assert.Equal(Newcomer.Fine, limit.TakeAccount(IPAddress.Parse($"198.51.100.{i}")));
        }

        Assert.Equal(Newcomer.TooManyInAll, limit.TakeAccount(IPAddress.Parse("203.0.113.7")));
        _clock.Now += TimeSpan.FromMinutes(61);
        Assert.Equal(Newcomer.Fine, limit.TakeAccount(IPAddress.Parse("203.0.113.7")));
    }

    private sealed class HandClock : TimeProvider
    {
        public DateTimeOffset Now { get; set; } = new(2026, 12, 27, 12, 0, 0, TimeSpan.Zero);

        public override DateTimeOffset GetUtcNow() => Now;
    }
}
