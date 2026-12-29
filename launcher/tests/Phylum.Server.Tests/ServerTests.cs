using System.Text.Json;
using System.IO.Compression;
using Microsoft.Extensions.Configuration;
using Microsoft.Extensions.DependencyInjection;
using Microsoft.Extensions.Logging.Abstractions;
using Phylum.Fleets;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Linux;
using Phylum.Launcher.Application.Friends;
using Phylum.Launcher.Domain.Friends;
using Phylum.Launcher.Domain.Profiles;
using Phylum.Launcher.Infrastructure;
using Phylum.Launcher.Infrastructure.Friends;
using Phylum.Launcher.Infrastructure.Logs;
using Phylum.Launcher.Infrastructure.Profiles;
using Phylum.Server.Accounts;

namespace Phylum.Server.Tests;

public sealed class ServerTests : IDisposable
{
    private readonly LauncherFolders _folders;
    private readonly string _root = Directory.CreateTempSubdirectory("phylum-server-").FullName;

    private readonly AccountStore _accounts;
    private readonly BackupKeeper _backups;
    private readonly ServerOptions _options = new();

    public ServerTests()
    {
        _folders = new LauncherFolders(Path.Combine(_root, "data"), Path.Combine(_root, "data", "server"), Path.Combine(_root, "programs"));
        _accounts = new AccountStore(_folders, new ServerOptions());
        _backups = new BackupKeeper(_folders, _options, _accounts, TimeProvider.System, NullLogger<BackupKeeper>.Instance);
    }

    public void Dispose()
    {
        _backups.Dispose();
        _accounts.Dispose();
        Microsoft.Data.Sqlite.SqliteConnection.ClearAllPools();
        Directory.Delete(_root, recursive: true);
    }

    private Orders OrdersFor(OpenedDoor opened) =>
        new(opened, new AccountAdmin(_accounts, TimeProvider.System), new Shelter(_folders).Vault, new ServerIdentity(new MemoryProfiles(), _options), _options, new SettingsKeeper(_folders, _options, NullLogger<SettingsKeeper>.Instance),
            new PlayersData(opened, new AccountAdmin(_accounts, TimeProvider.System), new PlayerBook(_accounts, _options, TimeProvider.System), new ChangeBook(_accounts, TimeProvider.System), new Shelter(_folders).Vault, _options),
            new Giving(new AccountAdmin(_accounts, TimeProvider.System), new ChangeBook(_accounts, TimeProvider.System), new Shelter(_folders).Vault, new Catalogue(null)), _backups, new BackupWish(_folders, TimeProvider.System), TimeProvider.System, NullLogger<Orders>.Instance);

    [Fact]
    public async Task The_panel_has_a_place_of_its_own_to_give_orders_and_change_the_settings()
    {
        var place = Path.Combine(_folders.Data, "panel", "desk.sock");
        Directory.CreateDirectory(Path.GetDirectoryName(place)!);
        using var desk = new Desk(_folders, OrdersFor(new OpenedDoor()), NullLogger<Desk>.Instance, place);
        await desk.StartAsync(default);
        for (var i = 0; !File.Exists(place) && i < 200; ++i)
        {
            await Task.Delay(10);
        }

        string[] host = [DeskTalk.As, DeskTalk.Admin, "The Host"];
        Assert.Contains("not open yet", await DeskTalk.AskAsync(place, [.. host, "who"], default), StringComparison.Ordinal);
        // Without a name nobody could tell later who it was, and a moderator has no business with the settings
        foreach (string[] order in new string[][] { ["who"], [DeskTalk.Settings], [DeskTalk.As, "king", "Ana", "who"], [DeskTalk.As, DeskTalk.Moderator, "Ana", DeskTalk.Settings] })
        {
            Assert.Equal(Orders.None, await DeskTalk.AskAsync(place, order, default));
        }
        var now = JsonSerializer.Deserialize((await DeskTalk.AskAsync(place, [.. host, DeskTalk.Settings], default))!, DeskJson.Default.SettingsAnswer)!;
        var words = Enumerable.Range(0, 500).Select(i => $"word{i}").ToList();  // Far longer than an order
        var after = await DeskTalk.AskAsync(place, [.. host, DeskTalk.Settings, JsonSerializer.Serialize(now.Settings with { Chat = now.Settings.Chat with { BlockedWords = words } }, DeskJson.Default.HostSettings)], default);
        Assert.Equal(words, JsonSerializer.Deserialize(after!, DeskJson.Default.SettingsAnswer)!.Settings.Chat.BlockedWords);
        Assert.Equal(UnixFileMode.None, File.GetUnixFileMode(place) & (UnixFileMode.OtherRead | UnixFileMode.OtherWrite));

        await desk.StopAsync(default);
        Assert.Null(await DeskTalk.AskAsync(place, [.. host, "who"], default));
    }

    [Fact]
    public async Task Only_its_own_user_can_give_orders_and_they_are_answered()
    {
        var opened = new OpenedDoor();
        using var desk = new Desk(_folders, OrdersFor(opened), NullLogger<Desk>.Instance);
        await _accounts.PrepareAsync(default);
        await desk.StartAsync(default);
        for (var i = 0; !File.Exists(Desk.PlaceIn(_folders)) && i < 200; ++i)
        {
            await Task.Delay(20);
        }
        Assert.Equal(UnixFileMode.UserRead | UnixFileMode.UserWrite, File.GetUnixFileMode(Desk.PlaceIn(_folders)));
        Assert.Contains("not open yet", await Desk.AskAsync(_folders, ["invite"], default), StringComparison.Ordinal);

        var door = new FakeDoor(RunningFleets.Of(new FakeGame(FakeGames.Usual)));
        ProfileName.TryCreate("Silver Gecko", out var name);
        door.Here.Add(new Visitor(KeyFingerprint.Of(ProfileKey.New().PublicKey.Span), name!, null));
        using var shown = opened.Show(door);

        Assert.True(Invitation.TryRead(await Desk.AskAsync(_folders, ["invite"], default), out _));
        Assert.Equal("Silver Gecko", await Desk.AskAsync(_folders, ["who"], default));
        Assert.Equal("203.0.113.7", await Desk.AskAsync(_folders, ["address"], default));
        Assert.StartsWith("phylum://203.0.113.7/", await Desk.AskAsync(_folders, ["address", "full"], default), StringComparison.Ordinal);
        Assert.Equal("Nobody is called No One here.", await Desk.AskAsync(_folders, ["remove", "No", "One"], default));
        await new AccountEntry(_accounts, new ServerOptions { Entry = EntryKind.Public }, new NewcomerLimit(TimeProvider.System), TimeProvider.System)
            .AskAsync(new Caller(door.Here[0], ReadOnlyMemory<byte>.Empty, null, System.Net.IPAddress.Loopback), default);
        Assert.Equal("silver gecko is off the list.", await Desk.AskAsync(_folders, ["remove", "silver", "gecko"], default));
        Assert.Equal("Nobody is here.", await Desk.AskAsync(_folders, ["who"], default));
        Assert.Equal("There is no such order.", await Desk.AskAsync(_folders, ["format", "the", "disk"], default));

        await desk.StopAsync(default);
        Assert.Null(await Desk.AskAsync(_folders, ["who"], default));
    }

    [Fact]
    public async Task Sending_somebody_away_is_answered_at_once_and_keeps_nobody_waiting()
    {
        var opened = new OpenedDoor();
        using var desk = new Desk(_folders, OrdersFor(opened), NullLogger<Desk>.Instance);
        await desk.StartAsync(default);
        await Task.Delay(200);
        await _accounts.PrepareAsync(default);
        var door = new FakeDoor(RunningFleets.Of(new FakeGame(FakeGames.Usual))) { GoodbyeTakes = TimeSpan.FromSeconds(8) };
        ProfileName.TryCreate("Silver Gecko", out var name);
        door.Here.Add(new Visitor(KeyFingerprint.Of(ProfileKey.New().PublicKey.Span), name!, null));
        using var shown = opened.Show(door);

        await new AccountEntry(_accounts, new ServerOptions { Entry = EntryKind.Public }, new NewcomerLimit(TimeProvider.System), TimeProvider.System)
            .AskAsync(new Caller(door.Here[0], ReadOnlyMemory<byte>.Empty, null, System.Net.IPAddress.Loopback), default);

        var removing = Desk.AskAsync(_folders, ["remove", "Silver", "Gecko"], default);
        await Task.Delay(200);

        Assert.NotNull(await Desk.AskAsync(_folders, ["who"], default).WaitAsync(TimeSpan.FromSeconds(2)));
        Assert.Contains("Silver Gecko", await removing.WaitAsync(TimeSpan.FromSeconds(12)), StringComparison.Ordinal);
        await desk.StopAsync(default);
    }

    [Theory, InlineData("unlock"), InlineData("lock"), InlineData("grant"), InlineData("take"), InlineData("withdraw")]
    public async Task A_moderator_can_neither_give_nor_take_anything(string order)
    {
        await _accounts.PrepareAsync(default);
        var opened = new OpenedDoor();
        using var shown = opened.Show(new FakeDoor(RunningFleets.Of(new FakeGame(FakeGames.Usual))));

        Assert.Equal("Only an admin can do that.", await OrdersFor(opened).DoAsync([order, "Ana,", "pick"], new Giver("Mia", IsAdmin: false), default));
        Assert.NotEqual("Only an admin can do that.", await OrdersFor(opened).DoAsync([order, "Ana,", "pick"], new Giver("Host", IsAdmin: true), default));
    }

    [Fact]
    public async Task The_admin_can_allow_ban_and_list_players()
    {
        await _accounts.PrepareAsync(default);
        var opened = new OpenedDoor();
        var orders = OrdersFor(opened);
        var entry = new AccountEntry(_accounts, _options, new NewcomerLimit(TimeProvider.System), TimeProvider.System);
        var door = new FakeDoor(RunningFleets.Of(new FakeGame(FakeGames.Usual)));
        using var shown = opened.Show(door);
        ProfileName.TryCreate("Silver Gecko 7", out var name);
        var gecko = new Visitor(KeyFingerprint.Of(ProfileKey.New().PublicKey.Span), name!, null);
        await entry.AskAsync(new Caller(gecko, ReadOnlyMemory<byte>.Empty, null, System.Net.IPAddress.Loopback), default);

        Assert.Matches("^@[0-9]+  Silver Gecko 7  \\(just now, key [0-9a-f]{4}\\)$", await Do("waiting"));
        var before = await LookAsync();
        Assert.Equal((true, 0, "Silver Gecko 7", false), (before.IsWhitelist, before.Players.Count, before.Waiting[0].Name, before.Waiting[0].IsKnown));
        Assert.Equal("Silver Gecko 7 can join now.", await Do("allow", "silver", "gecko", "7"));
        Assert.Equal("Nobody waits.", await Do("waiting"));
        door.Here.Add(gecko);
        Assert.Equal("Phylum Server  1 of 16: Silver Gecko 7", await Do("fleets"));
        Assert.Equal(("Silver Gecko 7", "", true, false), await LookAsync() is { Players: [var here], Waiting: [] } ? (here.Name, here.Fleet, here.IsAllowed, here.IsBanned) : default);

        Assert.StartsWith("For how long?", await Do("ban", "Silver", "Gecko"), StringComparison.Ordinal);
        Assert.StartsWith("For how long?", await Do("ban", "Silver"), StringComparison.Ordinal);
        Assert.StartsWith("Silver Gecko 7 is banned until ", await Do("ban", "Silver Gecko 7", "3", "insults", "others"), StringComparison.Ordinal);
        Assert.Empty(door.Here);
        Assert.Equal("Silver Gecko 7  (banned, last here just now)", await Do("players"));
        await Do("ban", "Silver Gecko 7,", "1", "again");
        Assert.Equal((null, true, "insults others", 3), (await LookAsync()).Players is [var banned] ? (banned.Fleet, banned.IsBanned, banned.BanReason, (int)Math.Round((banned.BannedUntil!.Value - DateTime.UtcNow).TotalDays)) : default);  // The longer one
        Assert.Equal("Silver Gecko 7 is no longer banned.", await Do("unban", "Silver Gecko 7"));
        Assert.Equal("Silver Gecko 7 is banned for ever.", await Do("ban", "Silver Gecko 7", "forever"));
        await Do("ban", "Silver Gecko 7,", "300");
        Assert.Equal((true, null), (await LookAsync()).Players is [var gone] ? (gone.IsBanned, gone.BannedUntil) : default);
        Assert.Equal("Nobody is called Nobody here.", await Do("ban", "Nobody", "3"));
        await Do("unban", "Silver Gecko 7");

        // Somebody could choose a name so that a ban hits another
        Assert.StartsWith("Do you mean Silver Gecko or Silver Gecko 7?", await Do("ban", "Silver", "Gecko", "7", "30", "cheats"), StringComparison.Ordinal);
        Assert.StartsWith("Silver Gecko 7 is banned until ", await Do("ban", "Silver", "Gecko", "7,", "30", "cheats"), StringComparison.Ordinal);
        Assert.Equal("Nobody is called Silver Gecko here.", await Do("ban", "Silver", "Gecko,", "7", "30", "cheats"));
        await Do("unban", "Silver Gecko 7");
        Assert.Equal("Silver Gecko 7 writes nothing in the chat for 60 minutes.", await Do("mute", "Silver", "Gecko", "7,", "60"));
        Assert.StartsWith("For how many minutes?", await Do("mute", "Silver"), StringComparison.Ordinal);
        Assert.Equal("Nobody is called Nobody here.", await Do("mute", "Nobody", "5"));
        var muted = Assert.IsType<Admission.Welcome>(await entry.AskAsync(new Caller(gecko, ReadOnlyMemory<byte>.Empty, null, System.Net.IPAddress.Loopback), default)).MutedUntil;
        Assert.InRange((muted!.Value - DateTimeOffset.UtcNow).TotalMinutes, 59, 60);
        Assert.NotNull((await LookAsync()).Players[0].MutedUntil);
        Assert.Equal("Silver Gecko 7 may write again.", await Do("unmute", "Silver", "Gecko", "7"));
        Assert.Equal([(gecko.Key, TimeSpan.FromHours(1)), (gecko.Key, null)], door.Muted);
        await Do("say", "Back", "in", "five", "minutes");
        Assert.Equal("Back in five minutes", Assert.Single(door.Said));
        door.Missed = ["Omega"];
        Assert.Equal("Not everybody can read it: Omega did not answer.", await Do("say", "Again"));

        Assert.Equal("There is nothing of Silver Gecko 7 from before.", await Do("earlier", "Silver Gecko 7"));
        var save = Assert.IsType<Admission.Welcome>(await entry.AskAsync(new Caller(gecko, ReadOnlyMemory<byte>.Empty, null, System.Net.IPAddress.Loopback), default)).Account;
        using var shelter = new Shelter(_folders);
        shelter.Write(save, dna: 40);
        await Backups.KeepAsync(_folders, SaveVault.Earlier, save, "<user><name>x</name><account><level>9</level><dna>70</dna></account></user>"u8.ToArray(), default);
        Assert.Equal("1  just now: level 9, 70 DNA, 0 heroes, 0 levels finished", await Do("earlier", "Silver", "Gecko", "7"));
        Assert.Equal([(1, 9, 70, 0, 0)], JsonSerializer.Deserialize(await Do(DeskTalk.Earlier, "Silver Gecko 7"), DeskJson.Default.IReadOnlyListEarlierView)!.Select(one => (one.Number, one.Level, one.Dna, one.Heroes, one.LevelsFinished)));
        Assert.Equal("[]", await Do(DeskTalk.Earlier, "Nobody"));
        Assert.Equal((1, 0, 1), await LookAsync("GECKO 7") is var found && await LookAsync("nobody") is var none ? (found.Found, none.Found, none.Counts.All) : default);
        Assert.StartsWith("There is no such save any more.", await Do("restore", "Silver", "Gecko", "7,", "2026-12-29T01:02:03.456Z"), StringComparison.Ordinal);
        Assert.StartsWith("Which one?", await Do("restore", "Silver", "Gecko"), StringComparison.Ordinal);
        Assert.StartsWith("There is no number 2.", await Do("restore", "Silver", "Gecko", "7,", "2"), StringComparison.Ordinal);
        door.Here.Add(gecko);
        Assert.StartsWith("Silver Gecko 7 is here.", await Do("restore", "Silver", "Gecko", "7", "1"), StringComparison.Ordinal);
        door.Here.Clear();
        Assert.StartsWith("Silver Gecko 7 has again what they had just now: level 9, 70 DNA", await Do("restore", "Silver", "Gecko", "7", "1"), StringComparison.Ordinal);
        Assert.Equal("70", shelter.Read(save));
        Assert.StartsWith("1  just now: level 3, 40 DNA", await Do("earlier", "Silver Gecko 7"), StringComparison.Ordinal);
        var first = JsonDocument.Parse(await Do(DeskTalk.Earlier, "Silver Gecko 7")).RootElement[0].GetProperty("Taken").GetString()!;  // As the page gets it
        Assert.Contains("level 3, 40 DNA", await Do("restore", "Silver Gecko 7,", first), StringComparison.Ordinal);
        Assert.Equal("40", shelter.Read(save));
        Assert.Contains("new recovery code", await Do("newcode", "Silver Gecko 7"), StringComparison.Ordinal);

        Task<string> Do(params string[] order) => orders.DoAsync(order, Giver.Console, default);
        async Task<PlayersAnswer> LookAsync(string? search = null) => JsonSerializer.Deserialize(await (search is null ? Do(DeskTalk.Players) : Do(DeskTalk.Players, JsonSerializer.Serialize(PlayersQuestion.Usual with { Search = search }, DeskJson.Default.PlayersQuestion))), DeskJson.Default.PlayersAnswer)!;
    }

    [Fact]
    public async Task A_moderator_can_do_less_than_an_admin_and_has_to_say_why()
    {
        await _accounts.PrepareAsync(default);
        var opened = new OpenedDoor();
        var orders = OrdersFor(opened);
        var door = new FakeDoor(RunningFleets.Of(new FakeGame(FakeGames.Usual)));
        using var shown = opened.Show(door);
        ProfileName.TryCreate("Silver Gecko", out var name);
        var gecko = new Visitor(KeyFingerprint.Of(ProfileKey.New().PublicKey.Span), name!, null);
        await new AccountEntry(_accounts, new ServerOptions { Entry = EntryKind.Public }, new NewcomerLimit(TimeProvider.System), TimeProvider.System).AskAsync(new Caller(gecko, ReadOnlyMemory<byte>.Empty, null, System.Net.IPAddress.Loopback), default);
        var (mia, host) = (new Giver("Mia", IsAdmin: false), new Giver("The Host", IsAdmin: true));

        Assert.Equal("Silver Gecko is not here.", await Do(mia, "kick Silver Gecko, 0 spam"));
        door.Here.Add(gecko);
        Assert.StartsWith("After how many minutes", await Do(mia, "kick Silver Gecko, 30 spam"), StringComparison.Ordinal);
        Assert.StartsWith("Write down why", await Do(mia, "kick Silver Gecko, 10"), StringComparison.Ordinal);
        Assert.Single(door.Here);
        Assert.Equal("Silver Gecko is being sent home, and can come back in 10 minutes.", await Do(mia, "kick Silver Gecko, 10 spam 5 times"));
        Assert.Equal(["spam 5 times"], door.Reasons);
        Assert.Empty(door.Here);

        Assert.StartsWith("A moderator can ban for 30 days", await Do(mia, "ban Silver Gecko, forever cheats"), StringComparison.Ordinal);
        Assert.StartsWith("A moderator can ban for 30 days", await Do(mia, "ban Silver Gecko, 31 cheats"), StringComparison.Ordinal);
        Assert.StartsWith("Write down why", await Do(mia, "ban Silver Gecko, 30"), StringComparison.Ordinal);
        Assert.StartsWith("Silver Gecko is banned until", await Do(mia, "ban Silver Gecko, 30 cheats"), StringComparison.Ordinal);
        Assert.Equal("Silver Gecko is no longer banned.", await Do(mia, "unban Silver Gecko"));
        await Do(host, "ban Silver Gecko, forever");
        Assert.Contains("Only an admin", await Do(mia, "unban Silver Gecko"), StringComparison.Ordinal);
        Assert.Equal("Silver Gecko is no longer banned.", await Do(host, "unban Silver Gecko"));

        Assert.StartsWith("Only an admin", await Do(mia, "remove Silver Gecko"), StringComparison.Ordinal);
        Assert.StartsWith("Put a comma", await Do(mia, "note Silver Gecko asked for help"), StringComparison.Ordinal);
        Assert.StartsWith("Put a comma", await Do(mia, "note Silver Gecko,"), StringComparison.Ordinal);
        Assert.StartsWith("Written down", await Do(mia, "note Silver Gecko, asked for help"), StringComparison.Ordinal);
        Assert.Equal("Nobody is called Nobody here.", await Do(mia, "note Nobody, x"));
        Assert.Equal(Orders.None, await orders.DoAsync([DeskTalk.Settings], mia, default));

        var page = await PageAsync(mia);
        Assert.Equal(["Note: asked for help", "Unbanned: ", "Banned: ", "Unbanned: ", "Banned: cheats", "Kicked: spam 5 times"], page.History.Select(one => $"{one.Kind}: {one.Text}"));
        Assert.Equal(["Mia", "The Host", "The Host", "Mia", "Mia", "Mia"], page.History.Select(one => one.By));
        Assert.Null(page.Visits);
        Assert.NotNull((await PageAsync(host)).Visits);
        Assert.Equal("null", await orders.DoAsync([DeskTalk.Player, "Nobody"], host, default));

        Task<string> Do(Giver by, string order) => orders.DoAsync(order.Split(' '), by, default);
        async Task<PlayerPage> PageAsync(Giver by) => JsonSerializer.Deserialize(await orders.DoAsync([DeskTalk.Player, "silver gecko"], by, default), DeskJson.Default.PlayerPage)!;
    }

    [Fact]
    public async Task The_accounts_in_a_backup_can_be_used()
    {
        await _accounts.PrepareAsync(default);
        var entry = new AccountEntry(_accounts, new ServerOptions { Entry = EntryKind.Public }, new NewcomerLimit(TimeProvider.System), TimeProvider.System);
        ProfileName.TryCreate("Ana", out var name);
        await entry.AskAsync(new Caller(new Visitor(KeyFingerprint.Of(ProfileKey.New().PublicKey.Span), name!, null), ReadOnlyMemory<byte>.Empty, null, System.Net.IPAddress.Loopback), default);
        using var keeper = new BackupKeeper(_folders, new ServerOptions(), _accounts, TimeProvider.System, NullLogger<BackupKeeper>.Instance);
        var pack = await keeper.KeepAsync(default);

        var elsewhere = Directory.CreateDirectory(Path.Combine(_root, "elsewhere")).FullName;
        await ZipFile.ExtractToDirectoryAsync(Path.Combine(_folders.Data, "backups", pack), elsewhere);
        using var restored = new AccountStore(new LauncherFolders(elsewhere, elsewhere, elsewhere), new ServerOptions());
        await restored.PrepareAsync(default);

        Assert.Equal("Ana", Assert.Single(await new AccountAdmin(restored, TimeProvider.System).PlayersAsync(default)).Name);
        Assert.False(File.Exists(Path.Combine(_folders.Data, "backups", "accounts.tmp")));
    }

    [Fact]
    public async Task An_order_that_fails_says_so()
    {
        var opened = new OpenedDoor();
        using var desk = new Desk(_folders, OrdersFor(opened), NullLogger<Desk>.Instance);
        await desk.StartAsync(default);
        await Task.Delay(200);
        using var shown = opened.Show(new FakeDoor(RunningFleets.Of(new FakeGame(FakeGames.Usual))));

        // The tables were never made
        Assert.Equal(Desk.Failed, await Desk.AskAsync(_folders, ["ban", "Ana", "7"], default));
        Assert.Equal(Desk.TooLong, await Desk.AskAsync(_folders, ["ban", "Ana", "7", new string('x', 2000)], default));

        await desk.StopAsync(default);
    }

    [Fact]
    public async Task A_caller_who_says_nothing_does_not_keep_others_from_giving_orders()
    {
        using var desk = new Desk(_folders, OrdersFor(new OpenedDoor()), NullLogger<Desk>.Instance);
        await desk.StartAsync(default);
        await Task.Delay(200);
        using var silent = new System.Net.Sockets.Socket(System.Net.Sockets.AddressFamily.Unix, System.Net.Sockets.SocketType.Stream, System.Net.Sockets.ProtocolType.Unspecified);
        await silent.ConnectAsync(new System.Net.Sockets.UnixDomainSocketEndPoint(Desk.PlaceIn(_folders)));

        Assert.NotNull(await Desk.AskAsync(_folders, ["who"], default).WaitAsync(TimeSpan.FromSeconds(10)));

        await desk.StopAsync(default);
    }

    [Fact]
    public async Task An_admin_can_go_back_to_a_backup_at_the_next_start_and_undo_it()
    {
        Directory.CreateDirectory(_folders.Saves);
        var (save, orders) = (Path.Combine(_folders.Saves, "one.xml"), OrdersFor(new OpenedDoor()));
        var (host, mia) = (new Giver("The Host", IsAdmin: true), new Giver("Mia", IsAdmin: false));
        await _accounts.PrepareAsync(default);
        await File.WriteAllTextAsync(Path.Combine(_folders.Data, "profiles.json"), "{}");
        await File.WriteAllTextAsync(save, "<user><name>Before</name></user>");
        foreach (var order in (string[])[DeskTalk.Backups, DeskTalk.BackupNow, DeskTalk.BackupRestore])
        {
            Assert.Equal(Orders.None, await orders.DoAsync([order], mia, default));
        }
        await AskAsync(DeskTalk.BackupNow);
        for (var i = 0; i < 500 && (await AskAsync(DeskTalk.Backups)).Packs.Count == 0; ++i)
        {
            await Task.Delay(10);
        }
        var pack = Assert.Single((await AskAsync(DeskTalk.Backups)).Packs);
        Assert.Equal((1, true), (pack.Players, pack.Bytes > 0));
        await File.WriteAllTextAsync(save, "<user><name>After</name></user>");
        await new AccountEntry(_accounts, new ServerOptions { Entry = EntryKind.Public }, new NewcomerLimit(TimeProvider.System), TimeProvider.System)
            .AskAsync(new Caller(new Visitor(KeyFingerprint.Of(ProfileKey.New().PublicKey.Span), ProfileName.TryCreate("Ana", out var ana) ? ana : null!, null), ReadOnlyMemory<byte>.Empty, null, System.Net.IPAddress.Loopback), default);
        Assert.Equal(1, await CountAsync());

        foreach (var wrong in (string[])["nobody.zip", "../accounts.db", "/etc/passwd"])
        {
            Assert.Equal(Orders.None, await orders.DoAsync([DeskTalk.BackupRestore, wrong], host, default));
        }
        var clock = new Clock { Now = DateTimeOffset.UtcNow.AddMinutes(1) };
        Assert.Null(await StartAsync());  // Nobody has wished for anything
        await AskAsync(DeskTalk.BackupRestore, pack.Name);
        await AskAsync(DeskTalk.BackupRestore);  // After all not
        Assert.Null(await StartAsync());
        await AskAsync(DeskTalk.BackupRestore, pack.Name);

        Assert.Contains("is back to how it was", await StartAsync(), StringComparison.Ordinal);
        Assert.Contains("Before", await File.ReadAllTextAsync(save), StringComparison.Ordinal);
        Assert.Equal(0, await CountAsync());
        Assert.Null(await StartAsync());  // Once
        var after = await AskAsync(DeskTalk.Backups);
        Assert.Equal((pack.Name, null, 2), (after.Last!.Name, after.Last.Problem, after.Packs.Count));
        Assert.Contains("After", await File.ReadAllTextAsync(Path.Combine(_folders.Data, after.Last.Aside!, "server", "storage", "user", "one.xml")), StringComparison.Ordinal);

        await AskAsync(DeskTalk.BackupRestore, after.Packs[0].Name);
        await StartAsync();
        Assert.Contains("After", await File.ReadAllTextAsync(save), StringComparison.Ordinal);

        pack = (await AskAsync(DeskTalk.Backups)).Packs[0];  // Only one is kept, and the first had to go by now
        // While somebody has wished for it, no other backup pushes it out
        await AskAsync(DeskTalk.BackupRestore, pack.Name);
        using (var keeper = new BackupKeeper(_folders, new ServerOptions { BackupsKept = 1 }, _accounts, new Clock { Now = clock.Now.AddMinutes(1) }, NullLogger<BackupKeeper>.Instance))
        {
            await keeper.KeepAsync(default);
        }
        Assert.Contains(pack.Name, (await AskAsync(DeskTalk.Backups)).Packs.Select(one => one.Name));
        clock.Now = DateTimeOffset.UtcNow.AddMinutes(20);
        Assert.Contains("too long ago", await StartAsync(), StringComparison.Ordinal);
        Assert.Contains("After", await File.ReadAllTextAsync(save), StringComparison.Ordinal);
        await AskAsync(DeskTalk.BackupRestore, pack.Name);
        await File.WriteAllTextAsync(Path.Combine(_folders.Data, "backups", pack.Name), "no pack");
        clock.Now = DateTimeOffset.UtcNow.AddMinutes(2);
        Assert.Contains("nothing has changed", await StartAsync(), StringComparison.Ordinal);
        Assert.NotNull((await AskAsync(DeskTalk.Backups)).Last!.Problem);
        Assert.Contains("After", await File.ReadAllTextAsync(save), StringComparison.Ordinal);

        async Task<string?> StartAsync()
        {
            using var keeper = new BackupKeeper(_folders, new ServerOptions { BackupsKept = 1 }, _accounts, clock, NullLogger<BackupKeeper>.Instance);
            clock.Now = clock.Now.AddSeconds(5);
            return await new BackupWish(_folders, clock).FulfilAsync((spare, cancellation) => keeper.KeepAsync(cancellation, spare), default);
        }
        async Task<int> CountAsync() => (await new AccountAdmin(_accounts, TimeProvider.System).PlayersAsync(default)).Count;
        async Task<BackupsAnswer> AskAsync(params string[] order) => JsonSerializer.Deserialize(await orders.DoAsync(order, host, default), DeskJson.Default.BackupsAnswer)!;
    }

    [Theory]
    [InlineData(0)]
    [InlineData(1)]
    [InlineData(2)]
    [InlineData(4)]
    public async Task Going_back_that_was_cut_off_is_undone(int moved)
    {
        // As it lies there after a power cut: so many parts are put aside already, and then so many of the backup have come
        string[] parts = ["profiles.json", "accounts.db"];
        string aside = Path.Combine(_folders.Data, "before-restore-20270101-000000"), coming = aside + ".tmp";
        foreach (var folder in (string[])[_folders.Data, aside, coming])
        {
            Directory.CreateDirectory(folder);
        }
        for (var i = 0; i < parts.Length; ++i)
        {
            await File.WriteAllTextAsync(Path.Combine(i < moved ? aside : _folders.Data, parts[i]), "ours");
            await File.WriteAllTextAsync(Path.Combine(i < moved - parts.Length ? _folders.Data : coming, parts[i]), "the backup's");
        }
        await File.WriteAllTextAsync(Path.Combine(_folders.Data, "restore-unfinished"), "before-restore-20270101-000000\nprofiles.json\naccounts.db");

        var told = await new BackupWish(_folders, TimeProvider.System).FulfilAsync((_, _) => throw new InvalidOperationException(), default);

        Assert.Contains("cut off", told, StringComparison.Ordinal);
        Assert.All(parts, part => Assert.Equal("ours", File.ReadAllText(Path.Combine(_folders.Data, part))));
        Assert.False(Directory.Exists(aside) || Directory.Exists(coming));
        Assert.False(BackupReader.UndoHalf(_folders));
    }

    [Fact]
    public async Task Going_back_on_a_new_computer_that_was_cut_off_leaves_nothing_of_it()
    {
        // There was nothing before, and the backup's key has come already. With it but without accounts, everybody would begin anew
        var coming = Path.Combine(_folders.Data, "before-restore-20270101-000000.tmp");
        Directory.CreateDirectory(coming);
        await File.WriteAllTextAsync(Path.Combine(_folders.Data, "profiles.json"), "the backup's");
        await File.WriteAllTextAsync(Path.Combine(coming, "accounts.db"), "the backup's");
        await File.WriteAllTextAsync(Path.Combine(_folders.Data, "restore-unfinished"), "before-restore-20270101-000000");

        Assert.True(BackupReader.UndoHalf(_folders));

        Assert.Empty(Directory.GetFileSystemEntries(_folders.Data));
    }

    [Theory]
    [InlineData("")]
    [InlineData("\n")]
    [InlineData(".")]
    [InlineData("..")]
    [InlineData("backups")]
    [InlineData("/")]
    [InlineData("before-restore-20270101-000000")]  // There is no such folder
    public async Task A_damaged_mark_deletes_nothing_and_no_server_starts(string mark)
    {
        Directory.CreateDirectory(Path.Combine(_folders.Data, "backups"));
        await File.WriteAllTextAsync(Path.Combine(_folders.Data, "profiles.json"), "ours");
        await File.WriteAllTextAsync(Path.Combine(_folders.Data, "backups", "one.zip"), "ours");
        await File.WriteAllTextAsync(Path.Combine(_folders.Data, "restore-unfinished"), mark);

        await Assert.ThrowsAsync<InvalidDataException>(() => new BackupWish(_folders, TimeProvider.System).FulfilAsync((_, _) => throw new InvalidOperationException(), default));

        Assert.Equal(["one.zip", "profiles.json", "restore-unfinished"], Directory.GetFiles(_folders.Data, "*", SearchOption.AllDirectories).Select(Path.GetFileName).Order(StringComparer.Ordinal));
    }

    [Fact]
    public async Task If_the_pictures_cannot_be_put_back_nothing_has_changed()
    {
        Directory.CreateDirectory(_folders.HeroPictures);
        await _accounts.PrepareAsync(default);
        await File.WriteAllTextAsync(Path.Combine(_folders.Data, "profiles.json"), "of the backup");
        await File.WriteAllTextAsync(Path.Combine(_folders.HeroPictures, "4_3_large.png"), "picture");
        var pack = await _backups.KeepAsync(default);
        await File.WriteAllTextAsync(Path.Combine(_folders.Data, "profiles.json"), "of now");
        File.Delete(Path.Combine(_folders.HeroPictures, "4_3_large.png"));
        File.SetUnixFileMode(_folders.HeroPictures, UnixFileMode.UserRead | UnixFileMode.UserExecute);  // As if the disk were full
        var wish = new BackupWish(_folders, TimeProvider.System);
        await wish.LeaveAsync(pack, default);

        Assert.Contains("nothing has changed", await wish.FulfilAsync((_, _) => Task.FromResult(""), default), StringComparison.Ordinal);

        File.SetUnixFileMode(_folders.HeroPictures, UnixFileMode.UserRead | UnixFileMode.UserWrite | UnixFileMode.UserExecute);
        Assert.Equal("of now", await File.ReadAllTextAsync(Path.Combine(_folders.Data, "profiles.json")));
        Assert.Empty(Directory.GetDirectories(_folders.Data, "before-restore-*"));
        await wish.LeaveAsync(pack, default);
        await wish.FulfilAsync((_, _) => Task.FromResult(""), default);
        Assert.Equal("of the backup", await File.ReadAllTextAsync(Path.Combine(_folders.Data, "profiles.json")));
        Assert.Equal("picture", await File.ReadAllTextAsync(Path.Combine(_folders.HeroPictures, "4_3_large.png")));
    }

    [Fact]
    public async Task A_damaged_older_backup_does_not_end_the_server()
    {
        await _accounts.PrepareAsync(default);
        await File.WriteAllTextAsync(Path.Combine(_folders.Data, "profiles.json"), "{}");
        Directory.CreateDirectory(_folders.HeroPictures);
        await File.WriteAllTextAsync(Path.Combine(_folders.HeroPictures, "4_3_large.png"), "picture");
        var clock = new Clock();
        using var keeper = new BackupKeeper(_folders, _options, _accounts, clock, NullLogger<BackupKeeper>.Instance);
        var first = Path.Combine(_folders.Data, "backups", await keeper.KeepAsync(default));
        var bytes = await File.ReadAllBytesAsync(first);
        bytes.AsSpan(0, 60).Clear();  // Its list of what is in it, at the end, is whole. The first thing in it is not
        await File.WriteAllBytesAsync(first, bytes);
        File.Delete(Path.Combine(_folders.HeroPictures, "4_3_large.png"));
        clock.Now = clock.Now.AddDays(1);

        await keeper.KeepAsync(default);

        Assert.True(File.Exists(Path.Combine(_folders.Data, "backups", "pictures", "4_3_large.png")));  // It may need that one
    }

    [Fact]
    public async Task A_backup_has_all_progress_and_the_key_and_only_the_last_ones_stay()
    {
        Directory.CreateDirectory(_folders.Saves);
        Directory.CreateDirectory(_folders.HeroPictures);
        await _accounts.PrepareAsync(default);
        await File.WriteAllTextAsync(Path.Combine(_folders.Saves, "one.xml"), "<user><name>One</name></user>");
        await File.WriteAllTextAsync(Path.Combine(_folders.Saves, "broken.xml"), "<user><name>Tw");
        await File.WriteAllTextAsync(Path.Combine(_folders.HeroPictures, "4_3_large.png"), "picture");
        await File.WriteAllTextAsync(Path.Combine(_folders.Data, "profiles.json"), "{}");
        var clock = new Clock();
        using var keeper = new BackupKeeper(_folders, new ServerOptions { BackupsKept = 2 }, _accounts, clock, NullLogger<BackupKeeper>.Instance);

        var first = await keeper.KeepAsync(default);
        await using (var pack = await ZipFile.OpenReadAsync(Path.Combine(_folders.Data, "backups", first)))
        {
            Assert.Equal(["accounts.db", "pictures.txt", "profiles.json", "server/storage/user/one.xml"], pack.Entries.Select(entry => entry.FullName).Order(StringComparer.Ordinal));
        }
        Assert.Equal(UnixFileMode.UserRead | UnixFileMode.UserWrite, File.GetUnixFileMode(Path.Combine(_folders.Data, "backups", first)));
        // Each picture once, and only as long as a backup needs it
        var kept = Path.Combine(_folders.Data, "backups", "pictures");
        File.Move(Path.Combine(_folders.HeroPictures, "4_3_large.png"), Path.Combine(_folders.HeroPictures, "4_5_large.png"));
        clock.Now = clock.Now.AddDays(1);
        var second = await keeper.KeepAsync(default);
        Assert.Equal(["4_3_large.png", "4_5_large.png"], Directory.GetFiles(kept).Select(Path.GetFileName).Order(StringComparer.Ordinal));
        clock.Now = clock.Now.AddDays(1);
        var third = await keeper.KeepAsync(default);
        Assert.Equal(["4_5_large.png"], Directory.GetFiles(kept).Select(Path.GetFileName));

        Assert.Equal([second, third], Directory.GetFiles(Path.Combine(_folders.Data, "backups")).Select(Path.GetFileName).Order(StringComparer.Ordinal));
    }

    [Fact]
    public async Task Going_back_to_a_backup_brings_all_of_then_and_puts_all_of_now_aside()
    {
        Directory.CreateDirectory(_folders.Saves);
        Directory.CreateDirectory(_folders.HeroPictures);
        await _accounts.PrepareAsync(default);
        string one = Path.Combine(_folders.Saves, "one.xml"), later = Path.Combine(_folders.Saves, "later.xml"), picture = Path.Combine(_folders.HeroPictures, "4_3_large.png");
        await File.WriteAllTextAsync(one, "<user><name>One</name></user>");
        await File.WriteAllTextAsync(picture, "picture");
        await File.WriteAllTextAsync(Path.Combine(_folders.Data, "profiles.json"), "{}");
        using var keeper = new BackupKeeper(_folders, new ServerOptions(), _accounts, new Clock(), NullLogger<BackupKeeper>.Instance);
        var name = await keeper.KeepAsync(default);
        await File.WriteAllTextAsync(one, "<user><name>Changed</name></user>");
        await File.WriteAllTextAsync(later, "<user/>");
        await File.WriteAllTextAsync(_accounts.File + "-wal", "what a server that was killed leaves behind");
        File.Delete(picture);

        var aside = await BackupReader.RestoreAsync(_folders, name, TimeProvider.System, default);

        Assert.Equal(("<user><name>One</name></user>", "picture"), (await File.ReadAllTextAsync(one), await File.ReadAllTextAsync(picture)));
        Assert.False(File.Exists(later));  // Whose account is not there either
        Assert.False(File.Exists(_accounts.File + "-wal"));
        Assert.Equal("<user><name>Changed</name></user>", await File.ReadAllTextAsync(Path.Combine(aside, "server", "storage", "user", "one.xml")));
        Assert.True(File.Exists(Path.Combine(aside, "accounts.db-wal")));

        await File.WriteAllTextAsync(Path.Combine(_folders.Data, "backups", "broken.zip"), "no pack");
        await Assert.ThrowsAsync<InvalidDataException>(() => BackupReader.RestoreAsync(_folders, "broken.zip", TimeProvider.System, default));
        Assert.True(File.Exists(one));
        Assert.Empty(Directory.GetDirectories(_folders.Data, "*.tmp"));
    }

    [Fact]
    public async Task A_backup_that_cannot_be_read_keeps_all_pictures()
    {
        Directory.CreateDirectory(_folders.HeroPictures);
        await _accounts.PrepareAsync(default);
        await File.WriteAllTextAsync(Path.Combine(_folders.HeroPictures, "4_3_large.png"), "picture");
        var clock = new Clock();
        using var keeper = new BackupKeeper(_folders, new ServerOptions(), _accounts, clock, NullLogger<BackupKeeper>.Instance);
        var first = await keeper.KeepAsync(default);
        await File.WriteAllTextAsync(Path.Combine(_folders.Data, "backups", first), "no pack");
        File.Delete(Path.Combine(_folders.HeroPictures, "4_3_large.png"));
        clock.Now = clock.Now.AddDays(1);

        await keeper.KeepAsync(default);

        Assert.Single(Directory.GetFiles(Path.Combine(_folders.Data, "backups", "pictures")));
    }

    [Fact]
    public void Only_one_server_runs_on_a_folder()
    {
        var first = OnlyOne.TryBegin(_folders.Data);

        Assert.NotNull(first);
        Assert.Equal(UnixFileMode.UserRead | UnixFileMode.UserWrite, File.GetUnixFileMode(Path.Combine(_folders.Data, "running.lock")));  // Whoever can open it can hold it
        Assert.Null(OnlyOne.TryBegin(_folders.Data));
        first.Dispose();
        using var next = OnlyOne.TryBegin(_folders.Data);
        Assert.NotNull(next);
    }

    [Fact]
    public async Task The_first_backup_waits_until_there_is_something_to_keep()
    {
        using var keeper = new BackupKeeper(_folders, new ServerOptions(), _accounts, TimeProvider.System, NullLogger<BackupKeeper>.Instance);

        await keeper.StartAsync(default);
        await Task.Delay(300);
        await keeper.StopAsync(default);

        Assert.False(Directory.Exists(Path.Combine(_folders.Data, "backups")));
    }

    [Fact]
    public async Task A_log_that_grew_too_large_is_cut_while_the_game_server_writes_on()
    {
        Directory.CreateDirectory(_folders.Logs);
        var log = Path.Combine(_folders.Logs, "server.log");
        var program = Path.Combine(_root, "talker");
        File.WriteAllText(program, "#!/bin/sh\nhead -c 53000000 /dev/zero | tr '\\0' x\necho full\nread answer\necho \"after $answer\"\n");
        File.SetUnixFileMode(program, UnixFileMode.UserRead | UnixFileMode.UserExecute);
        var start = new Launcher.Linux.LinuxPrograms(null!).Server(program, log);
        start.RedirectStandardInput = true;
        using var talker = System.Diagnostics.Process.Start(start)!;
        for (var i = 0; !(File.Exists(log) && new FileInfo(log).Length > 53_000_000) && i < 500; ++i)
        {
            await Task.Delay(20);
        }

        LogCutter.Cut(_folders);
        await talker.StandardInput.WriteLineAsync("cut");
        await talker.WaitForExitAsync();
        LogCutter.Cut(_folders);  // Small now, so nothing happens

        Assert.Equal("after cut\n", File.ReadAllText(log));
        var earlier = File.ReadAllText(Path.Combine(_folders.Logs, "server-earlier.log"));
        Assert.Equal(5 * 1024 * 1024, earlier.Length);
        Assert.EndsWith("full\n", earlier, StringComparison.Ordinal);
    }

    [Fact]
    public void A_log_is_emptied_even_if_there_is_no_room_for_a_copy()
    {
        Directory.CreateDirectory(Path.Combine(_folders.Logs, "server-earlier.log"));  // So none can be written
        var log = Path.Combine(_folders.Logs, "server.log");
        using (var file = File.Create(log))
        {
            file.SetLength(LogCutter.Most + 1);
        }

        Assert.ThrowsAny<Exception>(() => LogCutter.Cut(_folders));

        Assert.Equal(0, new FileInfo(log).Length);
    }

    [Fact]
    public async Task The_servers_key_stays_when_its_name_changes()
    {
        var profiles = new MemoryProfiles();
        var before = await new ServerIdentity(profiles, new ServerOptions { Name = "One" }).GetAsync(default);

        var after = await new ServerIdentity(profiles, new ServerOptions { Name = "Two" }).GetAsync(default);

        Assert.Equal("Two", after.Name.Value);
        Assert.Equal(KeyFingerprint.Of(before.Key.PublicKey.Span), KeyFingerprint.Of(after.Key.PublicKey.Span));
    }

    [Theory]
    [InlineData("<b>", 16, 42200)]
    [InlineData("Fine", 0, 42200)]
    [InlineData("Fine", 201, 42200)]
    [InlineData("Fine", 16, 80)]
    public void Settings_that_make_no_sense_are_told(string name, int guests, int port) =>
        Assert.Single(new ServerOptions { Name = name, Guests = guests, Port = port }.Problems());

    [Fact]
    public void The_chats_settings_are_read_from_the_file()
    {
        var file = Path.Combine(_root, "appsettings.json");
        File.WriteAllText(file, """{ "HeroEditsPerHour": 5, "Chat": { "MessagesAtOnce": 3, "SecondsBetween": 0.5, "Lobby": false, "BlockedWords": [ "darn", "drat" ] } }""");
        var options = new ConfigurationBuilder().AddJsonFile(file).Build().Get<ServerOptions>()!;

        Assert.Empty(options.Problems());
        Assert.Equal((3, 0.5, false, 250), (options.Chat.MessagesAtOnce, options.Chat.SecondsBetween, options.Chat.Lobby, options.Chat.LongestMessage));
        Assert.Equal(["darn", "drat"], options.AllRules[0].Chat!.BlockedWords);
        Assert.Equal((true, 5), (options.AllRules[0].AreHeroCostsChecked, options.AllRules[0].HeroEditsPerHour));
        Assert.Single(new ServerOptions { Chat = new ChatRules { LongestMessage = 0 } }.Problems());
        Assert.Single(new ServerOptions { Chat = new ChatRules { SecondsBetween = -1 } }.Problems());
        Assert.Single(new ServerOptions { Chat = new ChatRules { BlockedWords = ["one,two"] } }.Problems());
    }

    [Fact]
    public async Task Only_old_pictures_that_no_hero_needs_are_cleared_away()
    {
        Directory.CreateDirectory(_folders.Saves);
        Directory.CreateDirectory(_folders.HeroPictures);
        await using var services = new ServiceCollection().AddLogging().AddSingleton(_folders).AddSingleton(TimeProvider.System).AddInfrastructure().AddLinux().BuildServiceProvider();
        var pictures = new LeftoverPictures(_folders, services.GetRequiredService<ISaveStore>(), TimeProvider.System);
        var save = Path.Combine(_folders.Saves, $"{SaveKey.NewAccount().Value}.xml");
        await File.WriteAllTextAsync(save, "<user><name>One</name><account/><creatures><creature><id>4</id><version>100</version></creature></creatures></user>");
        foreach (var name in new[] { "4_100_large.png", "4_100_thumb.png", "4_99_large.png", "4_99_thumb.png", "notes.png" })
        {
            await File.WriteAllTextAsync(Path.Combine(_folders.HeroPictures, name), "x");
            File.SetLastWriteTimeUtc(Path.Combine(_folders.HeroPictures, name), DateTime.UtcNow - PictureKeeper.StaysAtLeast - TimeSpan.FromHours(1));
        }
        await File.WriteAllTextAsync(Path.Combine(_folders.HeroPictures, "4_98_large.png"), "x");  // Edited just now

        Assert.Equal(2, await pictures.ClearAsync(PictureKeeper.StaysAtLeast, default));
        Assert.Equal(["4_100_large.png", "4_100_thumb.png", "4_98_large.png", "notes.png"], Directory.GetFiles(_folders.HeroPictures).Select(Path.GetFileName).Order(StringComparer.Ordinal));

        // With one save damaged, nobody knows what it needs
        File.SetLastWriteTimeUtc(Path.Combine(_folders.HeroPictures, "4_98_large.png"), DateTime.UtcNow.AddDays(-30));
        await File.WriteAllTextAsync(Path.Combine(_folders.Saves, $"{SaveKey.NewAccount().Value}.xml"), "<user><na");
        await Assert.ThrowsAsync<InvalidDataException>(() => pictures.ClearAsync(PictureKeeper.StaysAtLeast, default));
        Assert.True(File.Exists(Path.Combine(_folders.HeroPictures, "4_98_large.png")));
    }

    [Fact]
    public void PostgreSQL_needs_to_know_where() => Assert.Single(new ServerOptions { Database = DatabaseKind.PostgreSql }.Problems());

    [Fact]
    public void The_settings_are_fine_as_they_come() => Assert.Empty(new ServerOptions().Problems());

    [Fact]
    public void A_fleet_has_16_players_at_most_and_a_name_of_its_own()
    {
        Assert.Empty(new ServerOptions { Guests = 16, FleetNames = ["Alpha", "Omega 2"] }.Problems());
        Assert.Single(new ServerOptions { Guests = 30 }.Problems());
        Assert.Single(new ServerOptions { FleetNames = ["Alpha", "ALPHA"] }.Problems());
        Assert.Single(new ServerOptions { FleetNames = ["<b>"] }.Problems());
    }

    private sealed class Clock : TimeProvider
    {
        public DateTimeOffset Now { get; set; } = new(2026, 12, 26, 12, 0, 0, TimeSpan.Zero);

        public override DateTimeOffset GetUtcNow() => Now;

        public override long GetTimestamp() => Now.UtcTicks;

        public override long TimestampFrequency => TimeSpan.TicksPerSecond;
    }
}
