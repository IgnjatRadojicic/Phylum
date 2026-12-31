using System.Text;
using System.Xml.Linq;
using Microsoft.Data.Sqlite;
using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Domain.Campaign;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Infrastructure.Tests.Profiles;

/// <summary>With tables like those in Darkspin's server/sporenet/sqlstore/schema.go.</summary>
public sealed class DarkspinSavesTests : IDisposable
{
    private readonly TemporaryFolders _home = new();
    private readonly string _darkspin;

    public DarkspinSavesTests()
    {
        _darkspin = Path.Combine(TemporaryFolders.AddGame(_home.Steam), "darkspin");
        Directory.CreateDirectory(Path.Combine(_darkspin, "saves"));
    }

    private IDarkspinSaves Darkspin => _home.Get<IDarkspinSaves>();

    private string DatabasePath => Path.Combine(_darkspin, "saves", "darkspin.db");

    public void Dispose() => _home.Dispose();

    [Fact]
    public async Task A_profile_comes_over_with_all_it_has_while_Darkspin_runs()
    {
        using var running = Open();
        Run(running, Tables);
        AddUser(running, 1, "Mirelle", onboarding: 9000);
        Run(running, """
            INSERT INTO creature VALUES (1, 1, 'Blitz Alpha', 1, 0, 300, '', '', 1), (2, 1, 'Sage Alpha', 1, 12.5, 300, '', '', 1), (4, 1, 'Wraith Beta', 7, 3, 300, 'http://a', 'http://b', 1);
            INSERT INTO squad VALUES (1, 1, 'Slot 1', 'pve', 1, 0), (2, 1, 'Slot 2', 'pve', 2, 0), (4, 1, 'Arena', 'pvp', 1, 0);
            INSERT INTO squad_creature VALUES (1, 1, 4, 0), (1, 1, 1, 1), (1, 2, 2, 2), (1, 4, 1, 0);
            INSERT INTO part VALUES (1, 0, 11, 0, 0, 40, 4, 9, 0, 2, 0, 1, 1700000000, 0, 268, 12, 0, 10003);
            INSERT INTO part VALUES (1, 1, 12, 0, 1, 5, 0, 3, 0, 0, 0, 0, 1700000001, 0, 10835, 0, 0, 0);
            INSERT INTO part VALUES (1, 2, 13, 0, 0, 5, 0, 3, 2, 0, 0, 0, 1700000002, 99, 300, 0, 0, 0);
            INSERT INTO user_stat (user_id, pve_minion_kill, pve_damage_dealt) VALUES (1, 512, 1234.5);
            """);
        var before = Snapshot();

        Assert.True(await Darkspin.AreThereAsync(default));
        var found = Assert.Single((await Darkspin.ReadAsync(default)).Value!);
        Assert.Equal(("Mirelle", ProfilePicture.All[5], new SaveContents(3, 21, 4400, new CampaignProgress(true, 13))), (found.Name, found.Picture, found.Contents));
        Assert.Equal(before, Snapshot());  // Nothing of theirs has changed, and nothing is left beside it

        var profile = await _home.Get<ProfileService>().AddAsync(found);
        var save = XDocument.Load(_home.SavePath(profile.Save.Value)).Root!;
        var heroes = save.Element("creatures")!.Elements().ToDictionary(hero => hero.Attribute("template")!.Value, hero => hero.Element("id")!.Value);
        Assert.Equal(["Blitz Alpha", "Sage Alpha", "Wraith Beta"], heroes.Keys);
        Assert.All(heroes.Values, id => Assert.InRange(int.Parse(id, null), 1_000_000, int.MaxValue));
        Assert.Equal(3, heroes.Values.Distinct().Count());
        Assert.Equal([heroes["Wraith Beta"], heroes["Blitz Alpha"], "0", "0", "0", heroes["Sage Alpha"], "0", "0", "0"], save.Descendants("squad").SelectMany(squad => squad.Element("creatures")!.Elements()).Select(hero => hero.Attribute("id")!.Value));

        var items = save.Element("parts")!.Elements().ToList();
        Assert.Equal(["268", "10835"], items.Select(item => item.Element("rigblock_asset_id")!.Value));  // Not the one that was sold
        Assert.Equal((heroes["Wraith Beta"], "9", "2", "12", "10003"), (Of(items[0], "creature_id"), Of(items[0], "level"), Of(items[0], "rarity"), Of(items[0], "prefix_asset_id"), Of(items[0], "suffix_asset_id")));
        // The heroes' pictures name the items by these
        Assert.Equal(["11", "12"], items.Select(item => Of(item, "id")));
        Assert.Equal(("13", "1"), (save.Element("parts")!.Attribute("last_id")!.Value, save.Element("parts")!.Attribute("origin")!.Value));
        var account = save.Element("account")!;
        Assert.Equal(("9000", "240", "240", "4"), (Of(account, "new_player_progress"), Of(account, "unlock_inventory"), Of(account, "unlock_inventory_identify"), Of(account, "unlock_catalysts")));
        Assert.Equal(("512", "1234.5"), (Of(save.Element("stats")!, "pve_minionKills"), Of(save.Element("stats")!, "pve_damageDealt")));
        // Its pictures are not there, and the game would wait for them forever
        Assert.Equal("1", Of(save.Descendants("creature").Single(hero => hero.Attribute("template")?.Value == "Wraith Beta"), "version"));
    }

    [Fact]
    public async Task A_changed_hero_keeps_its_look()
    {
        using (var database = Open())
        {
            Run(database, Tables);
            AddUser(database, 3, "Tovan", onboarding: 3000);
            Run(database, "INSERT INTO creature VALUES (2, 3, 'Sage Alpha', 7, 0, 300, 'http://a', 'http://b', 3)");
        }
        Directory.CreateDirectory(Path.Combine(_darkspin, "creature_png"));
        await File.WriteAllBytesAsync(Path.Combine(_darkspin, "creature_png", "2_7_large.png"), Png(HeroLook.LargeSide));
        await File.WriteAllBytesAsync(Path.Combine(_darkspin, "creature_png", "2_7_thumb.png"), Png(HeroLook.ThumbSide));

        var profile = await _home.Get<ProfileService>().AddAsync(Assert.Single((await Darkspin.ReadAsync(default)).Value!));
        var store = _home.Get<ISaveStore>();
        var look = Assert.Single(await store.ReadLooksAsync((await store.ReadAsync(profile.Save, default))!, default));
        Assert.Equal(Png(HeroLook.LargeSide), look.Large.ToArray());
        // A squad was never stored, and nobody can play without one
        Assert.Equal(look.Hero.ToString(null, null), XDocument.Load(_home.SavePath(profile.Save.Value)).Descendants("squad").First().Descendants("creature").First().Attribute("id")!.Value);
    }

    [Fact]
    public async Task Deleted_ones_and_those_in_the_tutorial_are_not_offered_and_a_bad_name_is_replaced()
    {
        using (var database = Open())
        {
            Run(database, Tables);
            foreach (var (id, name, onboarding) in ((int, string, int)[])[(1, "Gone_", 9000), (2, "New", 2000), (3, "Mirelle <3", 9000), (4, "Empty", 9000)])
            {
                AddUser(database, id, name, onboarding);
            }
            Run(database, """
                INSERT INTO creature SELECT 1, id, 'Blitz Alpha', 1, 0, 300, '', '', id FROM "user" WHERE id < 4;
                UPDATE "user" SET trmt_id = 1 WHERE id = 1;
                """);
        }
        var found = Assert.Single((await Darkspin.ReadAsync(default)).Value!);
        Assert.Equal("Mirelle <3", found.Name);
        var service = _home.Get<ProfileService>();
        await service.AddAsync(found);
        await service.AddAsync(found);  // Twice is fine: they are two profiles then
        Assert.Equal(2, (await service.GetAsync()).Profiles.Select(profile => profile.Name).Distinct().Count());
    }

    [Fact]
    public async Task What_we_do_not_know_is_not_imported()
    {
        Assert.False(await Darkspin.AreThereAsync(default));
        Assert.Equal(ProfileError.NotFound, (await Darkspin.ReadAsync(default)).Error);

        await File.WriteAllTextAsync(DatabasePath, "This is no database, but long enough to be taken for one.".PadRight(5000));
        Assert.Equal(ProfileError.DarkspinUnreadable, (await Darkspin.ReadAsync(default)).Error);

        File.Delete(DatabasePath);
        using (var database = Open())
        {
            Run(database, Tables);
            AddUser(database, 1, "Mirelle", onboarding: 9000);
            Run(database, "INSERT INTO creature VALUES (1, 1, 'Blitz Alpha', 1, 0, 300, '', '', 1); ALTER TABLE \"user\" RENAME COLUMN chain_progression TO campaign");
        }
        Assert.Equal(ProfileError.DarkspinUnknown, (await Darkspin.ReadAsync(default)).Error);

        using (var database = Open())
        {
            Run(database, "DROP TABLE squad");
        }
        Assert.Equal(ProfileError.DarkspinUnknown, (await Darkspin.ReadAsync(default)).Error);
    }

    /// <summary>Begins and ends as one of that size does.</summary>
    private static byte[] Png(int side) =>
    [
        0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0, 0, 0, 13, 0x49, 0x48, 0x44, 0x52, 0, 0, (byte)(side >> 8), (byte)side, 0, 0, (byte)(side >> 8), (byte)side,
        1, 0, 0, 0, 0, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82,
    ];

    private static string Of(XElement element, string name) => element.Element(name)!.Value;

    private string Snapshot() => string.Join('\n', Directory.GetFiles(_darkspin, "*", SearchOption.AllDirectories).Order(StringComparer.Ordinal)
        .Where(file => !file.EndsWith("-shm", StringComparison.Ordinal)).Select(file => $"{file} {new FileInfo(file).Length} {File.GetLastWriteTimeUtc(file):O}"));

    private SqliteConnection Open()
    {
        var database = new SqliteConnection($"Data Source={DatabasePath};Pooling=False");
        database.Open();
        Run(database, "PRAGMA journal_mode = WAL");
        return database;
    }

    private static void Run(SqliteConnection database, string commands)
    {
        using var command = database.CreateCommand();
        command.CommandText = commands;
        command.ExecuteNonQuery();
    }

    private static void AddUser(SqliteConnection database, int id, string name, int onboarding)
    {
        using var command = database.CreateCommand();
        command.CommandText = """
            INSERT INTO "user" (id, login_name, display_name, password, create_dt, onboarding_progress, chain_progression, creature_reward, level, xp, dna, avatar_id, unlock_catalyst, unlock_inventory, unlock_inventory_identify, unlock_fuel_tank, unlock_editor_flair_slot)
            VALUES ($id, $name, $name, '', '', $onboarding, 13, 2, 21, 50000, 4400, 5, 4, 2, 240, 3, 3)
            """;
        command.Parameters.AddWithValue("$id", id);
        command.Parameters.AddWithValue("$name", name);
        command.Parameters.AddWithValue("$onboarding", onboarding);
        command.ExecuteNonQuery();
    }

    private static readonly string Tables = new StringBuilder("""
        CREATE TABLE "user" (id INTEGER PRIMARY KEY AUTOINCREMENT, trmt_id INTEGER NOT NULL DEFAULT 0, login_name TEXT NOT NULL COLLATE NOCASE UNIQUE, display_name TEXT NOT NULL, password TEXT NOT NULL, create_dt TEXT NOT NULL,
            onboarding_progress INTEGER NOT NULL DEFAULT 0, chain_progression INTEGER NOT NULL DEFAULT 0, creature_reward INTEGER NOT NULL DEFAULT 0, default_deck_pve_id INTEGER NOT NULL DEFAULT 1, level INTEGER NOT NULL DEFAULT 1,
            xp INTEGER NOT NULL DEFAULT 0, dna INTEGER NOT NULL DEFAULT 0, avatar_id INTEGER NOT NULL DEFAULT 0, cashout_bonus_time INTEGER NOT NULL DEFAULT 0, star_level INTEGER NOT NULL DEFAULT 0, unlock_catalyst INTEGER NOT NULL DEFAULT 0,
            unlock_diagonal_catalyst INTEGER NOT NULL DEFAULT 0, unlock_inventory INTEGER NOT NULL DEFAULT 0, unlock_fuel_tank INTEGER NOT NULL DEFAULT 0, unlock_pve_deck INTEGER NOT NULL DEFAULT 0, unlock_pvp_deck INTEGER NOT NULL DEFAULT 0,
            unlock_stat INTEGER NOT NULL DEFAULT 0, unlock_inventory_identify INTEGER NOT NULL DEFAULT 180, unlock_editor_flair_slot INTEGER NOT NULL DEFAULT 0);
        CREATE TABLE creature (id INTEGER NOT NULL, user_id INTEGER NOT NULL, template_name TEXT NOT NULL, version INTEGER NOT NULL, gear_score REAL NOT NULL, item_point REAL NOT NULL, large_image_url TEXT NOT NULL,
            thumb_image_url TEXT NOT NULL, creator_id INTEGER NOT NULL, PRIMARY KEY (id, user_id));
        CREATE TABLE squad (id INTEGER NOT NULL, user_id INTEGER NOT NULL, name TEXT NOT NULL, category TEXT NOT NULL, slot INTEGER NOT NULL, is_locked INTEGER NOT NULL, PRIMARY KEY (id, user_id));
        CREATE TABLE squad_creature (user_id INTEGER NOT NULL, squad_id INTEGER NOT NULL, creature_id INTEGER NOT NULL, position INTEGER NOT NULL, PRIMARY KEY (user_id, squad_id, position));
        CREATE TABLE part (user_id INTEGER NOT NULL, position INTEGER NOT NULL, item_id INTEGER NOT NULL DEFAULT 0, reference_id INTEGER NOT NULL DEFAULT 0, is_flair INTEGER NOT NULL, cost INTEGER NOT NULL, creature_id INTEGER NOT NULL,
            level INTEGER NOT NULL, market_status INTEGER NOT NULL, rarity INTEGER NOT NULL, status INTEGER NOT NULL, usage INTEGER NOT NULL, creation_date INTEGER NOT NULL, buyback_expires_at INTEGER NOT NULL DEFAULT 0,
            rigblock_asset_id INTEGER NOT NULL, prefix_asset_id INTEGER NOT NULL, prefix_secondary_asset_id INTEGER NOT NULL, suffix_asset_id INTEGER NOT NULL, PRIMARY KEY (user_id, position));
        CREATE TABLE user_stat (user_id INTEGER PRIMARY KEY, pve_minion_kill INTEGER NOT NULL DEFAULT 0, pve_special_kill INTEGER NOT NULL DEFAULT 0, pve_boss_kill INTEGER NOT NULL DEFAULT 0, pvp_win INTEGER NOT NULL DEFAULT 0,
            pvp_loss INTEGER NOT NULL DEFAULT 0, pvp_player_kill INTEGER NOT NULL DEFAULT 0
        """).AppendJoin("", from mode in (string[])["pve", "pvp"] from column in (string[])["play_time_second", "death", "damage_dealt", "damage_taken", "damage_maximum", "healing", "healing_received", "healing_maximum"] select $", {mode}_{column} REAL NOT NULL DEFAULT 0").Append(");").ToString();
}
