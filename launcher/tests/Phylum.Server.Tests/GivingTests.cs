using System.Text.Json;
using System.Xml.Linq;
using Microsoft.EntityFrameworkCore;
using Microsoft.Extensions.Logging.Abstractions;
using Phylum.Fleets;
using Phylum.Launcher.Application.Friends;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Domain.Friends;
using Phylum.Launcher.Domain.Profiles;
using Phylum.Launcher.Infrastructure;
using Phylum.Launcher.Infrastructure.GameData;
using Phylum.Server.Accounts;

namespace Phylum.Server.Tests;

/// <summary>What an admin gives and takes: each thing once, whatever crashes on the way between the door, the fleet and back.</summary>
public sealed class GivingTests : IAsyncLifetime, IDisposable
{
    private const uint Blitz = 1667741389, Sage = 749013658;

    private static readonly Giver Host = new("Host", IsAdmin: true);

    private readonly string _folder = Directory.CreateTempSubdirectory("phylum-giving-").FullName;
    private readonly CancellationTokenSource _stop = new(TimeSpan.FromSeconds(30));
    private readonly List<IDisposable> _open = [];
    private readonly AccountStore _accounts;
    private readonly ChangeBook _book;
    private readonly Shelter _door;
    private readonly Giving _giving;
    private readonly FakeDoor _doorway = new(RunningFleets.Of(new FakeGame(FakeGames.Usual)));
    private FleetHarbour _harbour = null!;
    private SaveKey _ana = null!;
    private int _fleets;

    public GivingTests()
    {
        var data = Path.Combine(_folder, "door");
        _open.Add(_accounts = new AccountStore(new LauncherFolders(data, Path.Combine(data, "server"), data), new ServerOptions()));
        _book = new ChangeBook(_accounts, TimeProvider.System);
        _open.Add(_door = new Shelter(data, changes: _book));
        var pictures = Directory.CreateDirectory(Path.Combine(_folder, "pictures")).FullName;
        File.WriteAllBytes(Path.Combine(pictures, GameCatalogue.FileName), JsonSerializer.SerializeToUtf8Bytes(new GameCatalogue(
            [new CatalogueHero(Blitz, "Blitz Alpha", "Plasma", "Ravager"), new CatalogueHero(Sage, "Sage Alpha", "Bio", "Tempest")],
            [new CatalogueItem(268, "Thermic Spur", "Offense", ["Plasma"], ["Ravager"], 5, 100, false, 1), new CatalogueItem(10300, "Bone Mantle", "Defense", ["Necro"], ["Sentinel"], 60, 1000, true, 2)],
            [new CatalogueName(10270, "Zelem's", "Maldri", "Quantum", ["Ravager"], 31)]),
            CatalogueJson.Default.GameCatalogue));
        _giving = new Giving(new AccountAdmin(_accounts, TimeProvider.System), _book, _door.Vault, new Catalogue(pictures));
    }

    public async Task InitializeAsync()
    {
        await _accounts.PrepareAsync(default);
        _harbour = new FleetHarbour(_folder, new FleetNames([]), new ServerSize(5), new FleetRules(new ServerRules()), _door.Vault, NullLogger<FleetHarbour>.Instance);
        _harbour.Open();
        await new AccountEntry(_accounts, new ServerOptions { Entry = EntryKind.Public }, new NewcomerLimit(TimeProvider.System), TimeProvider.System)
            .AskAsync(new Caller(new Visitor(KeyFingerprint.Of(ProfileKey.New().PublicKey.Span), NameOf("Ana"), null), ReadOnlyMemory<byte>.Empty, null, System.Net.IPAddress.Loopback), default);
        await using var db = _accounts.Open();
        _ana = SaveKey.TryCreate((await db.Accounts.SingleAsync()).Save, out var save) ? save : null!;
        Directory.CreateDirectory(_door.Folders.Saves);
        WriteSave(_door, new XElement("creatures", HeroOf(4, "Blitz Alpha")), new XElement("part", new XElement("id", 7), new XElement("rigblock_asset_id", 268), new XElement("level", 20), new XElement("creature_id", 0)),
            new XElement("part", new XElement("id", 8), new XElement("rigblock_asset_id", 268), new XElement("level", 21), new XElement("creature_id", 4)));
    }

    public async Task DisposeAsync()
    {
        await _harbour.DisposeAsync();
        _open.AsEnumerable().Reverse().ToList().ForEach(one => one.Dispose());
        Directory.Delete(_folder, recursive: true);
    }

    public void Dispose() => _stop.Dispose();

    private static ProfileName NameOf(string text) => ProfileName.TryCreate(text, out var name) ? name : null!;

    private static XElement HeroOf(int id, string name) => new("creature", new XAttribute("template", name), new XElement("id", id), new XElement("version", 1));

    private void WriteSave(Shelter where, XElement heroes, params XElement[] items) => new XElement("user", new XElement("name", "Ana"), new XElement("password", ""),
        new XElement("account", new XElement("dna", 100), new XElement("level", 3), new XElement("id", 77), new XElement("creature_rewards", 2), new XElement("unlock_inventory", 60)), heroes, new XElement("parts", items)).Save(where.PathOf(_ana));

    private Task<string> GrantAsync(params string[] what) => _giving.GrantAsync(_doorway, "Ana", what, Host, default);

    private Task<string> UnlockAsync(string hero) => _giving.UnlockAsync(_doorway, "Ana", hero, Host, default);

    private Task<string> LockAsync(string hero) => _giving.LockAsync(_doorway, "Ana", hero, Host, default);

    private Task<string> TakeAsync(params string[] what) => _giving.TakeAsync(_doorway, "Ana", what, Host, default);

    private async Task<(ChangeState State, ChangeAnswer? Answer)> LastAsync()
    {
        await using var db = _accounts.Open();
        var last = await db.Changes.OrderByDescending(one => one.Id).FirstAsync();
        return (last.State, last.Answer);
    }

    private async Task<string[]> HistoryAsync()
    {
        await using var db = _accounts.Open();
        return [.. (await db.History.OrderBy(one => one.Id).ToListAsync()).Select(one => $"{one.Kind} {one.Text} by {one.By}")];
    }

    private int HeroesIn(Shelter where, string name) => XElement.Load(where.PathOf(_ana)).Descendants("creature").Count(hero => hero.Attribute("template")?.Value == name);

    private async Task<(FleetSession Session, Shelter Fleet, FleetTests.GameOfATest Game)> FleetAsync()
    {
        var (fleet, game) = (new Shelter(Path.Combine(_folder, $"fleet{_fleets}")), new FleetTests.GameOfATest());
        _open.AddRange([game, fleet]);
        game.Changing = (save, change) => Change(fleet, save, change);
        _ = new FleetShip(FleetHarbour.PlaceOf(_folder, _fleets++), (_, _, _) => Task.FromResult<FleetGame?>(new FleetGame(game, fleet.Saves, fleet.Pictures)), NullLogger.Instance).RunAsync(default);
        return ((FleetSession)(await _harbour.StartAsync(_stop.Token)).Value!, fleet, game);
    }

    /// <summary>As the game server does it: the change and its number go into the save together, and one that is there already is only answered.</summary>
    private static ChangeAnswer? Change(Shelter fleet, SaveKey save, AccountChange change)
    {
        var user = XElement.Load(fleet.PathOf(save));
        var changes = user.Element("changes") ?? new XElement("changes");
        if (changes.Elements().Any(one => one.Value == change.Number))
        {
            return ChangeAnswer.Done;
        }
        if (change.Kind == ChangeKind.GiveHero)
        {
            user.Element("creatures")!.Add(HeroOf(9, "Sage Alpha"));
        }
        if (changes.Parent is null)
        {
            user.Add(changes);
        }
        changes.Add(new XElement("change", change.Number));
        user.Save(fleet.PathOf(save));
        return ChangeAnswer.Done;
    }

    private Task AdmitAsync(FleetSession session) => session.AdmitAsync(new Launcher.Application.Playing.Player(_ana, NameOf("Ana"), null), SignInTicket.New());

    [Fact]
    public async Task For_somebody_who_is_away_it_waits_and_is_done_before_they_sign_in()
    {
        Assert.Equal("Sage Alpha is unlocked for Ana at the next sign-in.", await UnlockAsync("sage alpha"));
        Assert.Equal(0, HeroesIn(_door, "Sage Alpha"));
        var (session, fleet, game) = await FleetAsync();
        await using var ending = session;

        await AdmitAsync(session);

        Assert.StartsWith($"change GiveHero {Sage}", game.Heard.First(), StringComparison.Ordinal);
        Assert.StartsWith("admit", game.Heard.Last(), StringComparison.Ordinal);
        Assert.Equal((1, 1), (HeroesIn(fleet, "Sage Alpha"), HeroesIn(_door, "Sage Alpha")));
        Assert.Equal((ChangeState.Done, ChangeAnswer.Done), await LastAsync());
        Assert.Equal(["Unlocked Sage Alpha by Host"], await HistoryAsync());
    }

    [Fact]
    public async Task For_somebody_who_plays_it_is_done_at_once()
    {
        var (session, _, _) = await FleetAsync();
        await using var ending = session;
        await AdmitAsync(session);

        Assert.StartsWith("Done: Sage Alpha is unlocked for Ana.", await UnlockAsync("Sage Alpha"), StringComparison.Ordinal);
        Assert.Equal("Done: Ana gets Thermic Spur (rare, level 30).", await GrantAsync("item", "268", "30", "rare"));

        Assert.Equal(1, HeroesIn(_door, "Sage Alpha"));
    }

    [Fact]
    public async Task A_unique_item_is_granted_by_its_name()
    {
        var (session, _, game) = await FleetAsync();
        await using var ending = session;
        await AdmitAsync(session);

        Assert.Equal("Done: Ana gets Zelem's item for Maldri (unique, rare, level 40).", await GrantAsync("named", "10270", "40", "rare"));
        Assert.StartsWith("change GiveNamedItem 10270", game.Heard.Last(one => one.StartsWith("change", StringComparison.Ordinal)), StringComparison.Ordinal);
        Assert.Equal(["Granted Zelem's item for Maldri (unique, rare, level 40) by Host"], await HistoryAsync());
    }

    [Theory]
    [InlineData("There is no name with the number 10271.", "10271", "40", "rare")]
    [InlineData("Zelem's comes with a level from 31 to 400.", "10270", "30", "rare")]
    [InlineData("The rarity of a unique item is one of these: uncommon, rare, epic.", "10270", "40", "basic")]
    public async Task A_name_is_checked_before_anything_is_written_down(string answer, params string[] what)
    {
        Assert.Equal(answer, await GrantAsync(["named", .. what]));
        await using var db = _accounts.Open();
        Assert.False(await db.Changes.AnyAsync());
    }

    [Fact]
    public async Task If_the_answer_is_lost_it_is_asked_again_and_still_done_only_once()
    {
        var (session, fleet, game) = await FleetAsync();
        await using var ending = session;
        await AdmitAsync(session);
        game.Changing = (save, change) =>
        {
            Change(fleet, save, change);
            return null;  // Done and saved there, and nobody hears of it
        };
        await UnlockAsync("Sage Alpha");
        Assert.Equal((ChangeState.Waiting, null), await LastAsync());

        game.Changing = (save, change) => Change(fleet, save, change);
        using var keeper = new ChangeKeeper(_book, _door.Vault, TimeProvider.System, NullLogger<ChangeKeeper>.Instance);
        await keeper.TryAsync(default);

        Assert.Equal((ChangeState.Done, ChangeAnswer.Done), await LastAsync());
        Assert.Equal((1, 1), (HeroesIn(fleet, "Sage Alpha"), HeroesIn(_door, "Sage Alpha")));
        Assert.Equal(2, game.Heard.Count(one => one.StartsWith("change", StringComparison.Ordinal)));
        await keeper.TryAsync(default);
        Assert.Equal(2, game.Heard.Count(one => one.StartsWith("change", StringComparison.Ordinal)));
    }

    [Fact]
    public async Task If_the_fleet_dies_with_the_change_the_next_one_does_it()
    {
        var (first, fleet, game) = await FleetAsync();
        await AdmitAsync(first);
        game.Changing = (save, change) =>
        {
            Change(fleet, save, change);
            first.Kill();  // Before the door has got anything
            return ChangeAnswer.Done;
        };
        await UnlockAsync("Sage Alpha");
        await first.Ended.WaitAsync(_stop.Token);
        Assert.Equal((ChangeState.Waiting, null), await LastAsync());
        Assert.Equal(0, HeroesIn(_door, "Sage Alpha"));
        await first.DisposeAsync();

        var (second, other, _) = await FleetAsync();
        await using var ending = second;
        await AdmitAsync(second);

        Assert.Equal((ChangeState.Done, ChangeAnswer.Done), await LastAsync());
        Assert.Equal((1, 1), (HeroesIn(other, "Sage Alpha"), HeroesIn(_door, "Sage Alpha")));
        Assert.Equal(["Unlocked Sage Alpha by Host"], await HistoryAsync());
    }

    [Fact]
    public async Task A_fleet_that_only_says_that_it_is_done_is_not_believed()
    {
        var (session, _, game) = await FleetAsync();
        await using var ending = session;
        await AdmitAsync(session);
        game.Changing = (_, _) => ChangeAnswer.Done;

        await UnlockAsync("Sage Alpha");

        Assert.Equal((ChangeState.Waiting, null), await LastAsync());
        Assert.Empty(await HistoryAsync());
    }

    [Fact]
    public async Task While_the_door_cannot_store_it_it_waits()
    {
        var (session, _, _) = await FleetAsync();
        await using var ending = session;
        await AdmitAsync(session);
        _door.SavesAreClosed(true);
        try
        {
            await UnlockAsync("Sage Alpha");
            Assert.Equal((ChangeState.Waiting, null), await LastAsync());
        }
        finally
        {
            _door.SavesAreClosed(false);
        }
        using var keeper = new ChangeKeeper(_book, _door.Vault, TimeProvider.System, NullLogger<ChangeKeeper>.Instance);
        while ((await LastAsync()).State == ChangeState.Waiting)
        {
            await Task.Delay(200, _stop.Token);
            await keeper.TryAsync(default);
        }
        Assert.Equal((ChangeState.Done, 1), ((await LastAsync()).State, HeroesIn(_door, "Sage Alpha")));
    }

    [Theory, InlineData(ChangeAnswer.Worn, "That did not work. A hero wears it."), InlineData(ChangeAnswer.Full, "That did not work. They have no room for it.")]
    public async Task What_the_game_server_refuses_does_not_come_back(ChangeAnswer answer, string said)
    {
        var (session, _, game) = await FleetAsync();
        await using var ending = session;
        await AdmitAsync(session);
        game.Changing = (_, _) => answer;

        Assert.Equal(said, await TakeAsync("item", "7"));

        Assert.Equal((ChangeState.Refused, answer), await LastAsync());
        Assert.Empty(await _book.OfAsync(_ana, default));
        Assert.Empty(await HistoryAsync());
    }

    [Fact]
    public async Task During_a_level_a_hero_is_not_taken_but_afterwards()
    {
        WriteSave(_door, new XElement("creatures", HeroOf(4, "Blitz Alpha"), HeroOf(5, "Sage Alpha")));
        var (session, fleet, game) = await FleetAsync();
        await using var ending = session;
        await AdmitAsync(session);
        _doorway.Here.Add(new Visitor(KeyFingerprint.Of(ProfileKey.New().PublicKey.Span), NameOf("Ana"), null));
        game.Changing = (_, _) => ChangeAnswer.Later;

        Assert.Equal("Sage Alpha is locked for Ana as soon as it is possible, such as after the level that they are in.", await LockAsync("Sage Alpha"));

        Assert.Equal((ChangeState.Waiting, null), await LastAsync());
        game.Changing = (save, change) => Change(fleet, save, change);
        using var keeper = new ChangeKeeper(_book, _door.Vault, TimeProvider.System, NullLogger<ChangeKeeper>.Instance);
        await keeper.TryAsync(default);
        Assert.Equal((ChangeState.Done, ChangeAnswer.Done), await LastAsync());
        Assert.Equal(["Locked Sage Alpha by Host"], await HistoryAsync());
        Assert.Single(await _door.Vault.EarlierAsync(_ana, default));  // Their first visit was a moment ago, and that is what they had
    }

    [Fact]
    public async Task A_fleet_that_does_not_answer_keeps_nobody_from_signing_in()
    {
        for (var i = 0; i < 5; ++i)
        {
            await GrantAsync("pick");
        }
        var (session, _, game) = await FleetAsync();
        await using var ending = session;
        using var hanging = new ManualResetEventSlim();
        game.Changing = (_, _) =>
        {
            hanging.Wait(_stop.Token);
            return null;
        };

        var watch = System.Diagnostics.Stopwatch.StartNew();
        await AdmitAsync(session);

        Assert.InRange(watch.Elapsed.TotalSeconds, 0, 8);  // The player's launcher waits for ten
        Assert.StartsWith("admit", game.Heard.Last(), StringComparison.Ordinal);
        Assert.Single(game.Heard, one => one.StartsWith("change", StringComparison.Ordinal));
        Assert.Equal(5, (await _book.OfAsync(_ana, default)).Count);
        hanging.Set();
    }

    [Fact]
    public async Task Something_withdrawn_that_was_done_all_the_same_counts_as_done()
    {
        var (session, fleet, game) = await FleetAsync();
        await using var ending = session;
        await AdmitAsync(session);
        game.Changing = (save, change) =>
        {
            Change(fleet, save, change);
            return null;
        };
        await UnlockAsync("Sage Alpha");
        var waiting = Assert.Single(await _book.LastAsync("Ana", default));
        Assert.StartsWith("Sage Alpha does not wait", await _giving.WithdrawAsync("Ana", $"{waiting.Id}", default), StringComparison.Ordinal);
        Assert.Equal(ChangeState.Withdrawn, (await LastAsync()).State);

        Assert.True(await session.ReleaseAsync(_ana, _stop.Token));  // They leave, and the fleet brings what they have

        Assert.Equal((ChangeState.Done, ChangeAnswer.Done), await LastAsync());
        Assert.Equal(["Unlocked Sage Alpha by Host"], await HistoryAsync());
    }

    [Fact]
    public async Task Whoever_does_not_wait_for_the_answer_does_not_hear_that_it_failed()
    {
        var (session, _, game) = await FleetAsync();
        await using var ending = session;
        await AdmitAsync(session);
        using var gone = new CancellationTokenSource();
        game.Changing = (_, _) =>
        {
            gone.Cancel();
            return null;
        };

        Assert.Equal("Ana gets a hero pick at the next sign-in.", await _giving.GrantAsync(_doorway, "Ana", ["pick"], Host, gone.Token));

        Assert.Equal((ChangeState.Waiting, null), await LastAsync());
    }

    [Fact]
    public async Task What_waits_can_be_withdrawn()
    {
        await GrantAsync("pick");
        var waiting = Assert.Single(await _book.LastAsync("ana", default));
        Assert.Equal(("a hero pick", "GiveHeroPick", "Host", "Waiting", null), (waiting.Name, waiting.Kind, waiting.By, waiting.State, waiting.Problem));

        Assert.StartsWith("a hero pick does not wait for Ana any more.", await _giving.WithdrawAsync("Ana", $"{waiting.Id}", default), StringComparison.Ordinal);
        Assert.Equal("That does not wait any more.", await _giving.WithdrawAsync("Ana", $"{waiting.Id}", default));

        var (session, _, game) = await FleetAsync();
        await using var ending = session;
        await AdmitAsync(session);
        Assert.DoesNotContain(game.Heard, one => one.StartsWith("change", StringComparison.Ordinal));
    }

    [Fact]
    public async Task What_cannot_be_is_said_at_once_and_does_not_wait()
    {
        Assert.Equal("Ana has Blitz Alpha already.", await UnlockAsync("Blitz Alpha"));
        Assert.StartsWith("There is no hero called Blitz.", await UnlockAsync("Blitz"), StringComparison.Ordinal);
        Assert.Equal("Blitz Alpha is the only hero of Ana.", await LockAsync("Blitz Alpha"));
        Assert.Equal("Ana has no hero called Sage Alpha.", await LockAsync("Sage Alpha"));
        Assert.Equal("Blitz Alpha wears it. Only what lies in the bag can be taken.", await TakeAsync("item", "8"));
        Assert.Equal("Ana has no item with the number 9.", await TakeAsync("item", "9"));
        Assert.Equal("There is no item with the number 5.", await GrantAsync("item", "5", "30", "rare"));
        Assert.Equal("Thermic Spur comes with a level from 5 to 100.", await GrantAsync("item", "268", "101", "rare"));
        Assert.Equal("Bone Mantle comes with a level from 60 to 400.", await GrantAsync("item", "10300", "401", "rare"));
        Assert.StartsWith("The rarity is one of these", await GrantAsync("item", "268", "30", "7"), StringComparison.Ordinal);
        Assert.Equal(Giving.HelpGrant, await GrantAsync("dna", "5"));
        Assert.Equal(Giving.HelpTake, await TakeAsync("pick"));
        Assert.Equal("Nobody is called Bo here.", await _giving.GrantAsync(_doorway, "Bo", ["pick"], Host, default));
        Assert.Empty(await _book.LastAsync("Ana", default));

        for (var i = 0; i < ChangeBook.MostWaiting; ++i)
        {
            await GrantAsync("pick");
        }
        Assert.Equal("Too much waits for Ana already.", await GrantAsync("pick"));
    }

    [Fact]
    public async Task A_unique_item_is_asked_for_as_the_game_calls_its_rarity()
    {
        await GrantAsync("item", "10300", "60", "epic");
        await GrantAsync("item", "10300", "60", "basic");
        await GrantAsync("item", "268", "60", "epic");

        Assert.Equal([6, 4, 3], (await _book.OfAsync(_ana, default)).Select(one => one.Rarity));
    }

    [Fact]
    public async Task The_panel_sees_what_somebody_owns()
    {
        var owned = (await _door.Vault.BelongingsAsync(_ana))!;

        Assert.Equal((2, 60), (owned.Picks, owned.Room));
        Assert.Equal([new OwnedHero("Blitz Alpha", false)], owned.Heroes);
        Assert.Equal([new OwnedItem(7, 268, 0, 20, 0, null), new OwnedItem(8, 268, 0, 21, 0, "Blitz Alpha")], owned.Items);
        Assert.Equal("Blitz Alpha", SaveNumbers.Of(XElement.Load(_door.PathOf(_ana))).Hero);
    }
}
