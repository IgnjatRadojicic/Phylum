using System.IO.Compression;
using Microsoft.Extensions.Logging.Abstractions;
using Phylum.Launcher.Application.Friends;
using Phylum.Launcher.Domain.Friends;
using Phylum.Launcher.Domain.Profiles;
using Phylum.Launcher.Infrastructure;
using Phylum.Server.Accounts;

namespace Phylum.Server.Tests;

public sealed class ServerTests : IDisposable
{
    private readonly LauncherFolders _folders;
    private readonly string _root = Directory.CreateTempSubdirectory("phylum-server-").FullName;

    private readonly AccountStore _accounts;
    private readonly ServerOptions _options = new();

    public ServerTests()
    {
        _folders = new LauncherFolders(Path.Combine(_root, "data"), Path.Combine(_root, "data", "server"), Path.Combine(_root, "programs"));
        _accounts = new AccountStore(_folders, new ServerOptions());
    }

    public void Dispose()
    {
        _accounts.Dispose();
        Microsoft.Data.Sqlite.SqliteConnection.ClearAllPools();
        Directory.Delete(_root, recursive: true);
    }

    private Orders OrdersFor(OpenedDoor opened) =>
        new(opened, new AccountAdmin(_accounts, TimeProvider.System), new ServerIdentity(new MemoryProfiles(), _options), _options, TimeProvider.System, NullLogger<Orders>.Instance);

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

        var door = new FakeDoor(new FakeGame(FakeGames.Usual));
        ProfileName.TryCreate("Silver Gecko", out var name);
        door.Here.Add(new Visitor(KeyFingerprint.Of(ProfileKey.New().PublicKey.Span), name!, null));
        using var shown = opened.Show(door);

        Assert.True(Invitation.TryRead(await Desk.AskAsync(_folders, ["invite"], default), out _));
        Assert.Equal("Silver Gecko", await Desk.AskAsync(_folders, ["who"], default));
        Assert.Equal("203.0.113.7", await Desk.AskAsync(_folders, ["address"], default));
        Assert.StartsWith("phylum://203.0.113.7/", await Desk.AskAsync(_folders, ["address", "full"], default), StringComparison.Ordinal);
        Assert.Equal("Nobody is called No One here.", await Desk.AskAsync(_folders, ["remove", "No", "One"], default));
        Assert.Equal("silver gecko is being sent home, and can come back. To keep somebody away, use \"ban\".", await Desk.AskAsync(_folders, ["remove", "silver", "gecko"], default));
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
        var door = new FakeDoor(new FakeGame(FakeGames.Usual)) { GoodbyeTakes = TimeSpan.FromSeconds(8) };
        ProfileName.TryCreate("Silver Gecko", out var name);
        door.Here.Add(new Visitor(KeyFingerprint.Of(ProfileKey.New().PublicKey.Span), name!, null));
        using var shown = opened.Show(door);

        var removing = Desk.AskAsync(_folders, ["remove", "Silver", "Gecko"], default);
        await Task.Delay(200);

        Assert.NotNull(await Desk.AskAsync(_folders, ["who"], default).WaitAsync(TimeSpan.FromSeconds(2)));
        Assert.Contains("Silver Gecko", await removing.WaitAsync(TimeSpan.FromSeconds(12)), StringComparison.Ordinal);
        await desk.StopAsync(default);
    }

    [Fact]
    public async Task The_admin_can_allow_ban_and_list_players()
    {
        await _accounts.PrepareAsync(default);
        var opened = new OpenedDoor();
        var orders = OrdersFor(opened);
        var entry = new AccountEntry(_accounts, _options, new NewcomerLimit(TimeProvider.System), TimeProvider.System);
        var door = new FakeDoor(new FakeGame(FakeGames.Usual));
        using var shown = opened.Show(door);
        ProfileName.TryCreate("Silver Gecko 7", out var name);
        var gecko = new Visitor(KeyFingerprint.Of(ProfileKey.New().PublicKey.Span), name!, null);
        await entry.AskAsync(new Caller(gecko, ReadOnlyMemory<byte>.Empty, null, System.Net.IPAddress.Loopback), default);

        Assert.Matches("^@[0-9]+  Silver Gecko 7  \\(just now, key [0-9a-f]{4}\\)$", await Do("waiting"));
        Assert.Equal("Silver Gecko 7 can join now.", await Do("allow", "silver", "gecko", "7"));
        Assert.Equal("Nobody waits.", await Do("waiting"));
        door.Here.Add(gecko);

        Assert.StartsWith("For how long?", await Do("ban", "Silver", "Gecko"), StringComparison.Ordinal);
        Assert.StartsWith("For how long?", await Do("ban", "Silver"), StringComparison.Ordinal);
        Assert.StartsWith("Silver Gecko 7 is banned until ", await Do("ban", "Silver Gecko 7", "3", "insults", "others"), StringComparison.Ordinal);
        Assert.Empty(door.Here);
        Assert.Equal("Silver Gecko 7  (banned, last here just now)", await Do("players"));
        Assert.Equal("Silver Gecko 7 is no longer banned.", await Do("unban", "Silver Gecko 7"));
        Assert.Equal("Silver Gecko 7 is banned for ever.", await Do("ban", "Silver Gecko 7", "forever"));
        Assert.Equal("Nobody is called Nobody here.", await Do("ban", "Nobody", "3"));
        await Do("unban", "Silver Gecko 7");

        // Somebody could choose a name so that a ban hits another
        Assert.StartsWith("Do you mean Silver Gecko or Silver Gecko 7?", await Do("ban", "Silver", "Gecko", "7", "30", "cheats"), StringComparison.Ordinal);
        Assert.StartsWith("Silver Gecko 7 is banned until ", await Do("ban", "Silver", "Gecko", "7,", "30", "cheats"), StringComparison.Ordinal);
        Assert.Equal("Nobody is called Silver Gecko here.", await Do("ban", "Silver", "Gecko,", "7", "30", "cheats"));
        Assert.Contains("new recovery code", await Do("newcode", "Silver Gecko 7"), StringComparison.Ordinal);

        Task<string> Do(params string[] order) => orders.DoAsync(order, default);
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
        using var shown = opened.Show(new FakeDoor(new FakeGame(FakeGames.Usual)));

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
            Assert.Equal(["accounts.db", "profiles.json", "server/storage/creature_png/4_3_large.png", "server/storage/user/one.xml"], pack.Entries.Select(entry => entry.FullName).Order(StringComparer.Ordinal));
        }
        Assert.Equal(UnixFileMode.UserRead | UnixFileMode.UserWrite, File.GetUnixFileMode(Path.Combine(_folders.Data, "backups", first)));
        clock.Now = clock.Now.AddDays(1);
        var second = await keeper.KeepAsync(default);
        clock.Now = clock.Now.AddDays(1);
        var third = await keeper.KeepAsync(default);

        Assert.Equal([second, third], Directory.GetFiles(Path.Combine(_folders.Data, "backups")).Select(Path.GetFileName).Order(StringComparer.Ordinal));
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
    public void The_log_of_a_crash_is_kept_and_only_the_last_ones_stay()
    {
        Directory.CreateDirectory(_folders.Logs);
        var clock = new Clock();
        var crashes = new CrashLogs(_folders, clock);
        crashes.Keep();
        for (var i = 0; i < 12; ++i)
        {
            File.WriteAllText(Path.Combine(_folders.Logs, "server.log"), $"crash {i}");
            crashes.Keep();
            clock.Now = clock.Now.AddMinutes(1);
        }

        var kept = Directory.GetFiles(_folders.Logs, "crash-*.log").Order(StringComparer.Ordinal).Select(File.ReadAllText).ToList();
        Assert.Equal(10, kept.Count);
        Assert.Equal(("crash 2", "crash 11"), (kept[0], kept[^1]));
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
        using var limit = new LogLimit(_folders, TimeProvider.System, NullLogger<LogLimit>.Instance);

        limit.Cut();
        await talker.StandardInput.WriteLineAsync("cut");
        await talker.WaitForExitAsync();
        limit.Cut();  // Small now, so nothing happens

        Assert.Equal("after cut\n", File.ReadAllText(log));
        var earlier = File.ReadAllText(Path.Combine(_folders.Logs, "server-earlier.log"));
        Assert.Equal(5 * 1024 * 1024, earlier.Length);
        Assert.EndsWith("full\n", earlier, StringComparison.Ordinal);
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

    [Fact]
    public void The_wait_grows_with_each_crash_and_is_short_again_after_a_long_run()
    {
        var clock = new Clock();
        var restarts = new Restarts(clock);
        Assert.True(restarts.NextWait() < restarts.NextWait());
        Assert.True(restarts.NextWait() < restarts.NextWait());

        restarts.Started();
        clock.Now = clock.Now.AddHours(1);

        Assert.Equal(TimeSpan.FromSeconds(1), restarts.NextWait());
    }

    [Fact]
    public void After_a_long_run_the_waits_grow_too_if_it_does_not_start_again()
    {
        var clock = new Clock();
        var restarts = new Restarts(clock);
        restarts.Started();
        clock.Now = clock.Now.AddHours(3);

        var waits = new List<TimeSpan>();
        for (var i = 0; i < 4; ++i)
        {
            waits.Add(restarts.NextWait());
            clock.Now += waits[^1];
        }

        Assert.Equal([1, 5, 30, 120], waits.Select(wait => wait.TotalSeconds));
    }

    [Theory]
    [InlineData("<b>", 16, 42200)]
    [InlineData("Fine", 0, 42200)]
    [InlineData("Fine", 201, 42200)]
    [InlineData("Fine", 16, 80)]
    public void Settings_that_make_no_sense_are_told(string name, int guests, int port) =>
        Assert.Single(new ServerOptions { Name = name, Guests = guests, Port = port }.Problems());

    [Fact]
    public void PostgreSQL_needs_to_know_where() => Assert.Single(new ServerOptions { Database = DatabaseKind.PostgreSql }.Problems());

    [Fact]
    public void The_settings_are_fine_as_they_come() => Assert.Empty(new ServerOptions().Problems());

    private sealed class Clock : TimeProvider
    {
        public DateTimeOffset Now { get; set; } = new(2026, 12, 26, 12, 0, 0, TimeSpan.Zero);

        public override DateTimeOffset GetUtcNow() => Now;

        public override long GetTimestamp() => Now.UtcTicks;

        public override long TimestampFrequency => TimeSpan.TicksPerSecond;
    }
}
