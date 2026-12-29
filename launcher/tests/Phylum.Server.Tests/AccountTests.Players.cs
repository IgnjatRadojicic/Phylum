using Microsoft.EntityFrameworkCore;
using Microsoft.EntityFrameworkCore.Infrastructure;
using Microsoft.EntityFrameworkCore.Migrations;
using Microsoft.Extensions.Logging.Abstractions;
using Phylum.Launcher.Application.Friends;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Domain.Friends;
using Phylum.Launcher.Domain.Profiles;
using Phylum.Launcher.Domain.Servers;
using Phylum.Server.Accounts;

namespace Phylum.Server.Tests;

/// <summary>What the panel shows about players, and where that comes from.</summary>
public sealed partial class AccountTests
{
    private static readonly Giver Mia = new("Mia", IsAdmin: false);
    private static readonly Dictionary<string, string> Nobody = [];

    private PlayerBook Book => new(_store, new ServerOptions(), _clock);

    private DateTime Now => _clock.Now.UtcDateTime;

    private async Task<string[]> FindAsync(PlayersQuestion question, params string[] here) =>
        [.. (await Book.FindAsync(question, here.ToDictionary(name => name.ToUpperInvariant(), _ => "Alpha"), 0, default)).Players.Select(one => one.Name)];

    [Theory, MemberData(nameof(Databases))]
    public async Task Whoever_was_kicked_reads_why_and_comes_back_when_the_time_is_over(string database)
    {
        await OpenAsync(database, EntryKind.Public);
        var ana = NewKey();
        AssertIn(await ComeAsync("Ana", ana));

        Assert.Equal((ana, Now.AddMinutes(10)), await _admin.KickAsync("ana", TimeSpan.FromMinutes(10), "spam", Mia, default));

        var refused = Assert.IsType<Admission.Refused>(await ComeAsync("Ana", ana));
        Assert.Equal((Refusal.SentAway, "spam", _clock.Now.AddMinutes(10)), (refused.Why, refused.Text, refused.Until));
        Assert.False(await _entry.IsWelcomeAsync(ana, default));
        AssertIn(await ComeAsync("Bo", NewKey()));
        _clock.Now += TimeSpan.FromMinutes(10);
        Assert.True(await _entry.IsWelcomeAsync(ana, default));
        AssertIn(await ComeAsync("Ana", ana));

        await _admin.KickAsync("Ana", TimeSpan.FromHours(1), "again", Mia, default);
        await _admin.UnbanAsync("Ana", Giver.Console, default);  // It was a mistake
        AssertIn(await ComeAsync("Ana", ana));
        await _admin.KickAsync("Ana", TimeSpan.Zero, "wake up", Mia, default);
        AssertIn(await ComeAsync("Ana", ana));
        Assert.Null((await _admin.KickAsync("Nobody", TimeSpan.Zero, "", Mia, default)).Key);

        var history = (await Book.ReadAsync("ANA", Nobody, withVisits: false, default))!.History;
        Assert.Equal([("Kicked", "Mia", "wake up"), ("Unbanned", "(console)", null), ("Kicked", "Mia", "again"), ("Kicked", "Mia", "spam")], history.Select(one => (one.Kind, one.By, one.Text)));
        Assert.Equal([null, null, Now.AddHours(1), Now], history.Select(one => one.Until));
    }

    [Theory, MemberData(nameof(Databases))]
    public async Task A_second_kick_does_not_shorten_the_first(string database)
    {
        await OpenAsync(database, EntryKind.Public);
        var ana = NewKey();
        await ComeAsync("Ana", ana);
        var end = Now.AddHours(1);
        await _admin.KickAsync("Ana", TimeSpan.FromHours(1), "insults", Mia, default);

        Assert.Equal((ana, end), await _admin.KickAsync("Ana", TimeSpan.Zero, "me too", Mia, default));
        Assert.Equal((ana, end), await _admin.KickAsync("Ana", TimeSpan.FromMinutes(10), "me too", Mia, default));

        AssertRefused(Refusal.SentAway, await ComeAsync("Ana", ana));
        _clock.Now += TimeSpan.FromHours(1);
        Assert.Equal((ana, null), await _admin.KickAsync("Ana", TimeSpan.Zero, "", Mia, default));
        AssertIn(await ComeAsync("Ana", ana));
    }

    [Theory, MemberData(nameof(Databases))]
    public async Task What_an_admin_grants_waits_in_order_and_is_settled_once(string database)
    {
        await OpenAsync(database, EntryKind.Public);
        await ComeAsync("Ana", NewKey());
        await ComeAsync("Bo", NewKey());
        var book = new ChangeBook(_store, _clock);
        var ana = (await _admin.SaveOfAsync("Ana", default))!;
        var (hero, item) = (new AccountChange(AccountChange.NewNumber(), ChangeKind.GiveHero, uint.MaxValue, 0, 0, "Hello"), new AccountChange(AccountChange.NewNumber(), ChangeKind.TakeItem, 12, 0, 0, "Hello"));
        await book.AskAsync("ana", hero, "Blitz Alpha", Mia, default);
        await book.AskAsync("Ana", item, "Axe", Mia, default);
        Assert.Null(await book.AskAsync("Nobody", item, "Axe", Mia, default));

        Assert.Equal([hero, item], await book.OfAsync(ana, default));
        Assert.Empty(await book.OfAsync((await _admin.SaveOfAsync("Bo", default))!, default));
        Assert.Equal([ana], await book.WaitingAsync(default));
        await book.SettleAsync(ana, hero.Number, ChangeAnswer.Done, default);
        await book.SettleAsync(ana, hero.Number, ChangeAnswer.Done, default);
        await book.SettleAsync(ana, item.Number, ChangeAnswer.Worn, default);

        Assert.Empty(await book.WaitingAsync(default));
        Assert.Equal([("Axe", "Refused", "A hero wears it"), ("Blitz Alpha", "Done", null)], (await book.LastAsync("ANA", default)).Select(one => (one.Name, one.State, one.Problem)));
        Assert.Equal([("Unlocked", "Mia", "Blitz Alpha")], (await Book.ReadAsync("Ana", Nobody, withVisits: false, default))!.History.Select(one => (one.Kind, one.By, one.Text)));
    }

    [Fact]
    public async Task Neither_a_damaged_save_nor_a_database_that_is_away_ends_the_server()
    {
        await OpenAsync("Sqlite", EntryKind.Public);
        using var shelter = new Shelter(new Phylum.Launcher.Infrastructure.LauncherFolders(_root, Path.Combine(_root, "server"), _root), _clock);
        Directory.CreateDirectory(shelter.Folders.Saves);
        foreach (var (name, content) in new[] { ("Ana", "<user><na"), ("Bo", "<user><name>Bo</name><account><level>4</level></account></user>") })
        {
            await File.WriteAllTextAsync(shelter.PathOf(AssertIn(await ComeAsync(name, NewKey())).Account), content);
        }
        using (var keeper = Numbers(_store))
        {
            await keeper.StartAsync(default);
            for (var i = 0; i < 500 && (await Book.ReadAsync("Bo", Nobody, false, default))!.Numbers is null; ++i)
            {
                await Task.Delay(10);
            }
            Assert.False(keeper.ExecuteTask!.IsCompleted);
            await keeper.StopAsync(default);
        }
        Assert.Equal((null, 4), ((await Book.ReadAsync("Ana", Nobody, false, default))!.Numbers, (await Book.ReadAsync("Bo", Nobody, false, default))!.Numbers!.Level));

        // PostgreSQL wraps such a fault into another one than SQLite
        using var away = new AccountStore(shelter.Folders, new ServerOptions { Database = DatabaseKind.PostgreSql, Connection = "Host=127.0.0.1;Port=1;Timeout=1" });
        using var numbers = Numbers(away);
        using var visits = new VisitKeeper(new OpenedDoor(), away, new Hasty(), NullLogger<VisitKeeper>.Instance);
        await Assert.ThrowsAsync<InvalidOperationException>(() => visits.LookAsync(default));
        await numbers.StartAsync(default);
        await visits.StartAsync(default);
        await Task.Delay(1000);
        Assert.False(numbers.ExecuteTask!.IsCompleted);
        Assert.False(visits.ExecuteTask!.IsCompleted);
        await numbers.StopAsync(default);
        await visits.StopAsync(default);

        NumbersKeeper Numbers(AccountStore store) => new(shelter.Vault, shelter.Saves, shelter.Folders, store, _clock, NullLogger<NumbersKeeper>.Instance);
    }

    /// <summary>A clock whose waits are a hundred times shorter.</summary>
    private sealed class Hasty : TimeProvider
    {
        public override ITimer CreateTimer(TimerCallback callback, object? state, TimeSpan dueTime, TimeSpan period) => base.CreateTimer(callback, state, dueTime / 100, period / 100);
    }

    [Theory, MemberData(nameof(Databases))]
    public async Task Players_are_found_by_what_was_done_to_them_and_sorted_by_their_numbers(string database)
    {
        await OpenAsync(database, EntryKind.Public);
        foreach (var (name, from) in new[] { ("Ana", "203.0.113.1"), ("Bo", "203.0.113.2"), ("Cleo", "203.0.113.3"), ("Dan", "203.0.113.4") })
        {
            AssertIn(await ComeAsync(name, NewKey(), from: from));
            _clock.Now += TimeSpan.FromHours(1);
        }
        await _admin.BanAsync("Bo", TimeSpan.FromDays(1), "insults", Mia, default);
        await _admin.MuteAsync("Cleo", TimeSpan.FromHours(1), "caps", Mia, default);
        await _admin.KickAsync("Dan", TimeSpan.Zero, "spam", Mia, default);
        await using (var db = _store.Open())
        {
            foreach (var (name, level) in new[] { ("Ana", 9), ("Cleo", 20) })
            {
                var account = await db.Accounts.SingleAsync(one => one.Name == name);
                account.Numbers = new Numbers();
                account.Numbers.Take(new Phylum.Fleets.SaveNumbers(level, 0, 0, 0, 0, 100 - level, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, null), Now);
            }
            await db.SaveChangesAsync();
        }
        var usual = PlayersQuestion.Usual;

        Assert.Equal(["Dan", "Cleo", "Bo", "Ana"], await FindAsync(usual));
        Assert.Equal(["Ana", "Bo", "Cleo", "Dan"], await FindAsync(usual with { Sort = PlayerSort.Name, IsDescending = false }));
        Assert.Equal(["Cleo", "Ana", "Bo", "Dan"], await FindAsync(usual with { Sort = PlayerSort.Level }));
        Assert.Equal(["Bo", "Dan", "Ana", "Cleo"], await FindAsync(usual with { Sort = PlayerSort.Level, IsDescending = false }));
        Assert.Equal(["Ana", "Cleo", "Bo", "Dan"], await FindAsync(usual with { Sort = PlayerSort.Played }));
        Assert.Equal(["Ana"], await FindAsync(usual with { Filter = PlayerFilter.Here }, "ana"));
        Assert.Equal(["Bo"], await FindAsync(usual with { Filter = PlayerFilter.Banned }));
        Assert.Equal(["Cleo"], await FindAsync(usual with { Filter = PlayerFilter.Muted }));
        Assert.Equal(["Dan"], await FindAsync(usual with { Filter = PlayerFilter.Kicked }));
        Assert.Empty(await FindAsync(usual with { Filter = PlayerFilter.Kicked, Search = "ana" }));
        var (counts, found, players) = await Book.FindAsync(usual with { Search = "o" }, Nobody, 3, default);
        Assert.Equal((new PlayerCounts(4, 0, 3, 1, 1, 1), 2), (counts, found));
        Assert.Equal(("Bo", null, true, "insults", null), players[1] is var bo ? (bo.Name, bo.Fleet, bo.IsBanned, bo.BanReason, bo.Level) : default);

        _clock.Now += PlayerBook.Lately;
        Assert.Equal(new PlayerCounts(4, 0, 0, 0, 0, 0), (await Book.FindAsync(usual, Nobody, 0, default)).Counts);  // All of it is over
    }

    [Theory, MemberData(nameof(Databases))]
    public async Task A_list_too_long_for_one_page_has_more(string database)
    {
        await OpenAsync(database, EntryKind.Public);
        await using (var db = _store.Open())
        {
            db.Accounts.AddRange(Enumerable.Range(0, 60).Select(i => AccountKey.NewAccount(Name($"Player {i:00}"), NewKey() is var key ? AccountKey.Of(key) : "", Now)));
            await db.SaveChangesAsync();
        }
        var byName = PlayersQuestion.Usual with { Sort = PlayerSort.Name, IsDescending = false };

        Assert.Equal(("Player 00", 50), await FindAsync(byName) is var first ? (first[0], first.Length) : default);
        Assert.Equal(("Player 50", 10), await FindAsync(byName with { Page = 1 }) is var second ? (second[0], second.Length) : default);
        Assert.Empty(await FindAsync(byName with { Page = int.MaxValue }));
        Assert.Equal(50, (await FindAsync(byName with { Page = -1 })).Length);
    }

    [Theory, MemberData(nameof(Databases))]
    public async Task Visits_are_written_down_and_forgotten_after_a_while_but_not_the_hours(string database)
    {
        await OpenAsync(database, EntryKind.Public);
        var ana = NewKey();
        await ComeAsync("Ana", ana);
        var fleets = new RunningFleets();
        fleets.Add("Alpha", new FakeGame(FakeGames.Usual));
        var (opened, door) = (new OpenedDoor(), new FakeDoor(fleets));
        using var shown = opened.Show(door);
        var began = Now;

        using (var keeper = new VisitKeeper(opened, _store, _clock, NullLogger<VisitKeeper>.Instance))
        {
            await keeper.LookAsync(default);
            door.Here.Add(new Visitor(ana, Name("Ana"), null));
            for (var i = 0; i < 3; ++i)
            {
                await keeper.LookAsync(default);
                _clock.Now += TimeSpan.FromSeconds(30);
            }
        }
        using (var keeper = new VisitKeeper(opened, _store, _clock, NullLogger<VisitKeeper>.Instance))  // The door crashed. The time in between is nobody's
        {
            await keeper.LookAsync(default);
            _clock.Now += TimeSpan.FromMinutes(1);
            await keeper.LookAsync(default);
            door.Here.Clear();
            _clock.Now += TimeSpan.FromHours(5);
            await keeper.LookAsync(default);

            var page = (await Book.ReadAsync("Ana", Nobody, withVisits: true, default))!;
            Assert.Equal([new VisitView("Alpha", began.AddSeconds(90), began.AddSeconds(150)), new VisitView("Alpha", began, began.AddSeconds(60))], page.Visits);
            Assert.Equal((120, began.AddSeconds(150)), (page.Player.OnlineSeconds, page.Player.LastSeenAt));
            Assert.Null((await Book.ReadAsync("Ana", Nobody, withVisits: false, default))!.Visits);

            _clock.Now += VisitKeeper.Kept;
            await keeper.LookAsync(default);
        }
        var later = (await Book.ReadAsync("Ana", Nobody, withVisits: true, default))!;
        Assert.Empty(later.Visits!);
        Assert.Equal(120, later.Player.OnlineSeconds);
        Assert.Null(await Book.ReadAsync("Nobody", Nobody, withVisits: true, default));
    }

    [Theory, MemberData(nameof(Databases))]
    public async Task The_numbers_come_from_the_saves_and_follow_them(string database)
    {
        await OpenAsync(database, EntryKind.Public);
        var save = AssertIn(await ComeAsync("Ana", NewKey())).Account;
        using var shelter = new Shelter(new Phylum.Launcher.Infrastructure.LauncherFolders(_root, Path.Combine(_root, "server"), _root), _clock);
        using var keeper = new NumbersKeeper(shelter.Vault, shelter.Saves, shelter.Folders, _store, _clock, NullLogger<NumbersKeeper>.Instance);
        await keeper.CatchUpAsync(default);
        Assert.Null((await Book.ReadAsync("Ana", Nobody, withVisits: false, default))!.Numbers);  // No save yet

        Directory.CreateDirectory(shelter.Folders.Saves);
        await File.WriteAllTextAsync(shelter.PathOf(save), Text(level: 7, seconds: "5400"));
        await keeper.CatchUpAsync(default);  // As at the first start with this table
        Assert.Equal((7, 5400, 12_000_000, 0, 0), await NumbersAsync());

        // They play, and the last save comes back while the server closes
        await keeper.StartAsync(default);
        await Phylum.Launcher.Infrastructure.Friends.Backups.KeepAsync(shelter.Folders, Phylum.Fleets.SaveVault.Earlier, save, System.Text.Encoding.UTF8.GetBytes(Text(level: 8, seconds: "9e99")), default);
        Assert.True(await shelter.Vault.RestoreAsync(save, (await shelter.Vault.EarlierAsync(save, default))[0].Taken, default));
        await keeper.StopAsync(default);
        Assert.Equal((8, 1_000_000_000_000_000, 12_000_000, 0, 0), await NumbersAsync());

        static string Text(int level, string seconds) => $"""
            <user><name>Ana</name><account><level>{level}</level><id>5</id></account>
            <stats><pve_seconds>{seconds}</pve_seconds><pve_damageDealt>1.2e+07</pve_damageDealt><pve_deaths>-3</pve_deaths><pvp_wins>many</pvp_wins></stats></user>
            """;
        async Task<(int, long, long, long, long)> NumbersAsync() => (await Book.ReadAsync("Ana", Nobody, withVisits: false, default))!.Numbers is { } now ? (now.Level, now.Seconds, now.DamageDealt, now.Deaths, now.Wins) : default;
    }

    [Theory, MemberData(nameof(Databases))]
    public async Task Bans_from_before_there_was_a_history_are_in_it(string database)
    {
        await OpenAsync(database, EntryKind.Public);
        await ComeAsync("Ana", NewKey());
        await using var db = _store.Open();
        await db.GetService<IMigrator>().MigrateAsync("Mutes");
        var (from, until, lifted) = (Now, Now.AddDays(3), Now.AddDays(1));
        var ana = (await db.Database.SqlQuery<int>($"""SELECT "Id" AS "Value" FROM "Accounts" WHERE "Name" = 'Ana'""").ToListAsync())[0];
        await db.Database.ExecuteSqlAsync($"""INSERT INTO "Bans" ("AccountId", "Reason", "From", "Until", "LiftedAt") VALUES ({ana}, 'insults', {from}, {until}, {lifted})""");

        await _store.PrepareAsync(default);

        Assert.Equal([new HistoryView(lifted, "Unbanned", "(not recorded)", null, null), new HistoryView(from, "Banned", "(not recorded)", "insults", until)],
            (await Book.ReadAsync("Ana", Nobody, withVisits: false, default))!.History);
    }
}
