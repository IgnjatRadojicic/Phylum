using System.Buffers.Binary;
using System.Globalization;
using System.Net;
using System.Net.Http.Json;
using System.Security.Cryptography;
using System.Text.Json;
using Microsoft.AspNetCore.Builder;
using Microsoft.AspNetCore.Identity;
using Microsoft.EntityFrameworkCore;
using Microsoft.EntityFrameworkCore.Infrastructure;
using Microsoft.EntityFrameworkCore.Migrations;
using Microsoft.Extensions.DependencyInjection;
using Microsoft.Extensions.Logging;
using Phylum.Panel.Accounts;
using Phylum.Panel.Server;
using Phylum.Panel.Web;
using Phylum.Server;
using Phylum.Switch;

namespace Phylum.Panel.Tests;

/// <summary>The panel and the switch as they run, with a stand-in for Docker. The tests do what a browser does.</summary>
public sealed class PanelTests : IAsyncLifetime, IDisposable
{
    private const string Domain = "panel.example.com";

    private const string Password = "moss lantern 42";

    private readonly string _folder = Directory.CreateTempSubdirectory("phylum-panel-").FullName;
    private readonly LogOfATest _log = new();
    private readonly ClockOfATest _clock = new();
    private DockerOfATest _docker = null!;
    private DoorOfATest _door = null!;
    private Docker _line = null!;
    private WebApplication _switch = null!, _panel = null!;
    private Uri _place = null!, _web = null!;

    public async Task InitializeAsync()
    {
        var (docker, place) = (Path.Combine(_folder, "docker.sock"), Path.Combine(_folder, "run", "switch.sock"));
        _docker = new DockerOfATest(docker);
        _line = new Docker(docker);
        _door = new DoorOfATest(Path.Combine(_folder, "desk.sock"));
        _switch = SwitchProgram.Build(place, _line, "ours");
        await _switch.StartAsync();
        _panel = await PanelApp.BuildAsync(new PanelSettings(Path.Combine(_folder, "data"), Path.Combine(_folder, "keys"), place, Path.Combine(_folder, "desk.sock"), IPAddress.Loopback, 0, Domain, Pictures: Path.Combine(_folder, "pictures")), _clock);
        _panel.Services.GetRequiredService<ILoggerFactory>().AddProvider(_log);
        await _panel.StartAsync();
        (_place, _web) = (new Uri(_panel.Urls.First()), new Uri(_panel.Urls.Last()));
    }

    public async Task DisposeAsync()
    {
        await _panel.DisposeAsync();
        await _switch.DisposeAsync();
        await _docker.DisposeAsync();
        await _door.DisposeAsync();
        Directory.Delete(_folder, recursive: true);
    }

    public void Dispose()
    {
        _line.Dispose();
        _log.Dispose();
    }

    [Fact]
    public async Task Nothing_is_shown_or_done_before_both_steps_of_signing_in()
    {
        string[] places = ["/api/server", "/api/server/log/door", "/api/server/hour", "/api/diary", "/api/settings", "/api/settings/rules", "/api/restarts", "/api/fleets", "/api/backups", "/api/players", "/api/players/Silver%20Gecko/belongings", "/api/catalogue", "/api/catalogue/heroes/7", "/api/catalogue/items/7", "/api/users", "/api/not-there"], orders = ["/api/server/Stop", "/api/server/Start", "/api/server/Restart", "/api/server/command", "/api/users/invitations"];
        using var stranger = Browse();
        Assert.Equal("setup", await StageAsync(stranger));
        var secret = await MakeAccountAsync();
        using var half = Browse();
        Assert.Equal(HttpStatusCode.Unauthorized, await PostAsync(half, "/api/signin/code", new { code = CodeOf(secret) }));  // Not without the password
        Assert.Equal(HttpStatusCode.NoContent, await PostAsync(half, "/api/signin", new { name = "Host", password = Password }));

        foreach (var (browser, stage) in new[] { (stranger, "signin"), (half, "code") })
        {
            Assert.Equal(stage, await StageAsync(browser));
            foreach (var place in places)
            {
                Assert.Equal(HttpStatusCode.Unauthorized, await GetAsync(browser, place));
            }
            foreach (var order in orders)
            {
                Assert.Equal(HttpStatusCode.Unauthorized, await PostAsync(browser, order, new { }));
            }
        }
        Assert.Equal(HttpStatusCode.BadRequest, await PostAsync(half, "/api/signin/code", new { code = "000000" }));
        Assert.Equal(HttpStatusCode.NoContent, await PostAsync(half, "/api/signin/code", new { code = CodeOf(secret) }));
        Assert.Equal("in", await StageAsync(half));
        Assert.Equal(HttpStatusCode.OK, await GetAsync(half, "/api/server"));

        Assert.Equal(HttpStatusCode.OK, await PostAsync(half, "/api/signout", new { }));
        Assert.Equal("signin", await StageAsync(half));
        Assert.Equal(HttpStatusCode.Unauthorized, await GetAsync(half, "/api/server"));
        Assert.Empty(_docker.Asked);
    }

    [Fact]
    public async Task The_first_account_needs_the_code_from_the_log_and_the_phone_and_there_is_no_second()
    {
        using var browser = Browse();
        var (secret, packed) = await SecretAsync(browser);
        var code = _log.Codes.Single();
        Task<HttpStatusCode> SetUp(string setupCode, string? phoneCode = null, string password = Password, string? sealedSecret = null) =>
            PostAsync(browser, "/api/setup", new { setupCode, account = new { name = "Host", password, packed = sealedSecret ?? packed, phoneCode = phoneCode ?? CodeOf(secret) } });

        Assert.Equal(HttpStatusCode.BadRequest, await SetUp("ABCD-EFGH-JKLM"));
        Assert.Equal(HttpStatusCode.BadRequest, await SetUp(code, phoneCode: "000000"));
        Assert.Equal(HttpStatusCode.BadRequest, await SetUp(code, password: "short"));
        Assert.Equal(HttpStatusCode.BadRequest, await SetUp(code, sealedSecret: secret));  // One that somebody else thought of
        Assert.Empty(await UsersAsync());  // Not even half of one

        for (var i = 0; i < 4; ++i)
        {
            await SetUp("ABCD-EFGH-JKLM");
        }
        Assert.Equal(2, _log.Codes.Count);  // Whoever guesses has to begin anew
        Assert.Equal(HttpStatusCode.BadRequest, await SetUp(code));
        Assert.Empty(await UsersAsync());
        Assert.Equal(HttpStatusCode.OK, await SetUp(_log.Codes[^1]));
        var user = Assert.Single(await UsersAsync());
        Assert.True(user.TwoFactorEnabled);
        Assert.Equal(PanelRole.Admin, user.Role);

        Assert.Equal(HttpStatusCode.Unauthorized, await GetAsync(browser, "/api/setup"));
        Assert.Equal(HttpStatusCode.Unauthorized, await SetUp(_log.Codes[^1]));
        Assert.Single(await UsersAsync());
    }

    [Fact]
    public async Task Guessing_gets_slower_and_never_keeps_the_owner_out()
    {
        var secret = await MakeAccountAsync();
        using var browser = Browse();
        var watch = System.Diagnostics.Stopwatch.StartNew();
        for (var i = 0; i < 3; ++i)
        {
            Assert.Equal(HttpStatusCode.BadRequest, await PostAsync(browser, "/api/signin", new { name = "Host", password = "wrong wrong wrong" }));
        }
        watch.Restart();
        for (var i = 0; i < 2; ++i)
        {
            await PostAsync(browser, "/api/signin", new { name = "Host", password = "wrong wrong wrong" });
        }
        Assert.True(watch.Elapsed > TimeSpan.FromSeconds(3), $"{watch.Elapsed}");
        Assert.Equal(HttpStatusCode.NoContent, await PostAsync(browser, "/api/signin", new { name = "Host", password = Password }));  // Whoever knows it does not wait

        // With the password somebody is much further, so there the account closes, and for the emergency codes too
        for (var i = 0; i < 5; ++i)
        {
            Assert.Equal(HttpStatusCode.BadRequest, await PostAsync(browser, "/api/signin/code", new { code = i % 2 == 0 ? "000000" : "AAAAA-AAAAA" }));
        }
        Assert.Equal(HttpStatusCode.BadRequest, await PostAsync(browser, "/api/signin/code", new { code = CodeOf(secret) }));
        Assert.NotNull(Assert.Single(await UsersAsync()).LockoutEnd);
    }

    [Fact]
    public async Task The_server_goes_off_and_on_in_the_right_order_and_it_is_written_down()
    {
        using var browser = await SignInAsync();
        var release = new TaskCompletionSource();
        _docker.Slow = release.Task;

        Assert.Equal(HttpStatusCode.Accepted, await PostAsync(browser, "/api/server/Stop", new { }));
        await UntilAsync(async () => (await StatusAsync(browser)).GetProperty("doing").GetString() == "Stop");
        Assert.Equal(HttpStatusCode.Conflict, await PostAsync(browser, "/api/server/Start", new { }));  // One after the other
        Assert.Equal(["stop door"], _docker.Asked);  // Everybody's progress comes back before a fleet ends
        release.SetResult();
        await UntilAsync(async () => (await StatusAsync(browser)).GetProperty("services").EnumerateArray().All(one => !one.GetProperty("isRunning").GetBoolean()));
        await UntilAsync(async () => (await StatusAsync(browser)).GetProperty("doing").ValueKind == JsonValueKind.Null);
        Assert.Equal(["stop door", "stop fleet-1", "stop fleet-2"], _docker.Asked.Order(StringComparer.Ordinal));
        Assert.True(_docker.Running["panel"] && _docker.Running["switch"]);  // They are what turns it on again

        _docker.Asked.Clear();
        Assert.Equal(HttpStatusCode.Accepted, await PostAsync(browser, "/api/server/Start", new { }));
        await UntilAsync(() => Task.FromResult(_docker.Running["door"]));
        Assert.Equal("start door", _docker.Asked.Last());
        using var diary = JsonDocument.Parse(await TextAsync(browser, "/api/diary"));
        Assert.Equal(["started the server", "stopped the server", "signed in", "made the first account"], diary.RootElement.EnumerateArray().Select(entry => entry.GetProperty("what").GetString()));
    }

    [Fact]
    public async Task What_docker_cannot_do_is_told()
    {
        using var browser = await SignInAsync();
        _docker.IsBroken = true;

        Assert.Equal(HttpStatusCode.Accepted, await PostAsync(browser, "/api/server/Restart", new { }));

        await UntilAsync(async () => (await StatusAsync(browser)).GetProperty("problem").ValueKind == JsonValueKind.String);
    }

    [Theory]
    [InlineData("panel")]
    [InlineData("switch")]
    [InlineData("prepare")]
    [InlineData("fleet-10")]
    [InlineData("..%2F..%2Fimages")]
    [InlineData("door%3Fx")]
    public async Task Only_the_door_and_the_fleets_can_be_looked_into(string service)
    {
        using var browser = await SignInAsync();

        using var answer = await browser.GetAsync(new Uri($"/api/server/log/{service}", UriKind.Relative));

        Assert.Equal(HttpStatusCode.NotFound, answer.StatusCode);
        Assert.Empty(_docker.Asked);
    }

    [Fact]
    public async Task A_log_comes_without_tricks_and_each_line_once()
    {
        using var browser = await SignInAsync();

        using var first = JsonDocument.Parse(await TextAsync(browser, "/api/server/log/fleet-1"));

        Assert.Equal(["hello", "[31mred <b>"], first.RootElement.GetProperty("lines").EnumerateArray().Select(line => line.GetProperty("text").GetString()));
        var next = first.RootElement.GetProperty("next").GetString()!;
        await TextAsync(browser, $"/api/server/log/fleet-1?after={next}");
        await TextAsync(browser, "/api/server/log/fleet-1?after=0%26tail%3Dall");  // Nothing else gets through to Docker
        Assert.Equal(["log fleet-1 0", $"log fleet-1 {next}", "log fleet-1 0"], _docker.Asked);
        Assert.Equal("1798970403.000000000", next);  // A nanosecond after the last one, which was the last of its second
    }

    [Fact]
    public async Task How_much_the_server_uses_is_counted_as_docker_does()
    {
        using var browser = await SignInAsync();
        await UntilAsync(async () => (await StatusAsync(browser)).GetProperty("services").GetArrayLength() > 0);

        var services = (await StatusAsync(browser)).GetProperty("services").EnumerateArray().ToList();

        Assert.Equal(["door", "fleet-1", "fleet-2"], services.Select(one => one.GetProperty("name").GetString()));
        Assert.Equal((80.0, 200, 1000), (services[0].GetProperty("processor").GetDouble(), services[0].GetProperty("memory").GetInt64(), services[0].GetProperty("memoryLimit").GetInt64()));
    }

    [Fact]
    public async Task Other_pages_in_the_browser_get_nothing_and_cannot_give_orders()
    {
        using var browser = await SignInAsync();

        // A name of theirs that leads to this computer
        using var renamed = new HttpRequestMessage(HttpMethod.Get, "/api/me");
        renamed.Headers.Host = "evil.example";
        using var refused = await browser.SendAsync(renamed);
        Assert.Equal(HttpStatusCode.BadRequest, refused.StatusCode);

        // An order of theirs: from elsewhere, from another program's page on this computer, from a frame without a name, and from none at all
        foreach (var from in new[] { "https://evil.example", $"http://127.0.0.1:{_place.Port + 1}", $"http://localhost:{_place.Port}", "null", null })
        {
            Assert.Equal(HttpStatusCode.BadRequest, await PostAsync(browser, "/api/server/Stop", new { }, from));
        }
        Assert.Empty(_docker.Asked);

        using var page = await browser.GetAsync(new Uri("/api/me", UriKind.Relative));
        Assert.Contains("frame-ancestors 'none'", page.Headers.GetValues("Content-Security-Policy").Single(), StringComparison.Ordinal);
        Assert.Contains("script-src 'self';", page.Headers.GetValues("Content-Security-Policy").Single(), StringComparison.Ordinal);
        Assert.False(page.Headers.Contains("Access-Control-Allow-Origin"));
    }

    [Fact]
    public async Task Whoever_is_signed_in_stays_so_for_a_day_at_most()
    {
        using var browser = await SignInAsync();
        for (var hours = 0; hours < 22; hours += 11)
        {
            _clock.Ahead += TimeSpan.FromHours(11);
            Assert.Equal(HttpStatusCode.OK, await GetAsync(browser, "/api/server"));
            Assert.Equal(HttpStatusCode.OK, await GetAsync(browser, "/api/users"));
        }
        _clock.Ahead += TimeSpan.FromHours(3);
        Assert.Equal(HttpStatusCode.Unauthorized, await GetAsync(browser, "/api/server"));
        Assert.Equal("signin", await StageAsync(browser));
    }

    [Fact]
    public async Task Signing_out_counts_for_copies_of_the_cookie_too()
    {
        using var browser = await SignInAsync();
        using var before = await browser.GetAsync(new Uri("/api/me", UriKind.Relative));
        using var thief = new HttpClient(new HttpClientHandler { UseCookies = false }) { BaseAddress = _place };
        thief.DefaultRequestHeaders.Add("Cookie", _cookies.GetCookieHeader(_place));
        Assert.Equal(HttpStatusCode.OK, await GetAsync(thief, "/api/server"));

        await PostAsync(browser, "/api/signout", new { });

        Assert.Equal(HttpStatusCode.Unauthorized, await GetAsync(thief, "/api/server"));
    }

    [Fact]
    public async Task A_code_from_the_phone_works_once()
    {
        var secret = await MakeAccountAsync();
        async Task<HttpStatusCode> SignIn(int ahead)
        {
            using var browser = Browse();
            await PostAsync(browser, "/api/signin", new { name = "Host", password = Password });
            return await PostAsync(browser, "/api/signin/code", new { code = CodeOf(secret, ahead) });
        }

        Assert.Equal(HttpStatusCode.NoContent, await SignIn(0));
        Assert.Equal(HttpStatusCode.BadRequest, await SignIn(0));
        Assert.Equal(HttpStatusCode.BadRequest, await SignIn(-1));  // Nor an older one that is still good for Identity
        Assert.Equal(HttpStatusCode.NoContent, await SignIn(1));
    }

    [Fact]
    public async Task A_moderator_runs_the_server_and_nothing_else()
    {
        using var admin = await SignInAsync();
        using var moderator = await JoinAsync(await InviteAsync(admin));

        Assert.Equal("Moderator", await RoleAsync(moderator));
        Assert.Equal("Admin", await RoleAsync(admin));
        foreach (var place in new[] { "/api/server", "/api/server/hour", "/api/diary" })
        {
            Assert.Equal(HttpStatusCode.OK, await GetAsync(moderator, place));
        }
        Assert.Equal(HttpStatusCode.OK, await PostAsync(moderator, "/api/server/command", new { command = "who" }));
        Assert.Equal(HttpStatusCode.Accepted, await PostAsync(moderator, "/api/server/Restart", new { }));

        Assert.Equal(HttpStatusCode.Forbidden, await GetAsync(moderator, "/api/settings"));
        Assert.Equal(HttpStatusCode.Forbidden, await GetAsync(moderator, "/api/users"));
        Assert.Equal(HttpStatusCode.Forbidden, await PostAsync(moderator, "/api/users/invitations", new { note = "a friend" }));
        Assert.Equal(HttpStatusCode.Forbidden, await PostAsync(moderator, "/api/users/Host", null, Ours, HttpMethod.Delete));
        Assert.Equal(HttpStatusCode.Forbidden, await PostAsync(moderator, "/api/users/invitations/1", null, Ours, HttpMethod.Delete));
        Assert.Equal(HttpStatusCode.Forbidden, await PostAsync(moderator, "/api/settings", _door.Settings with { Name = "Theirs" }, Ours, HttpMethod.Put));
        Assert.Equal("Mine", _door.Settings.Name);
        Assert.Equal(2, (await UsersAsync()).Count);

        Assert.Equal(HttpStatusCode.BadRequest, await PostAsync(admin, "/api/users/Host", null, Ours, HttpMethod.Delete));  // Then nobody could look after it
        Assert.Equal(HttpStatusCode.NoContent, await PostAsync(admin, "/api/users/Mod", null, Ours, HttpMethod.Delete));
        Assert.Equal(HttpStatusCode.Unauthorized, await GetAsync(moderator, "/api/server"));  // At once
        Assert.Equal("removed the account Mod", (await DiaryAsync())[0]);
    }

    [Fact]
    public async Task A_link_makes_one_account_and_only_for_a_day()
    {
        using var admin = await SignInAsync();
        using var stranger = Browse();
        Assert.Equal(HttpStatusCode.Gone, await PostAsync(stranger, "/api/join/phone", new { code = "" }));
        Assert.Equal(HttpStatusCode.Gone, await PostAsync(stranger, "/api/join/phone", new { code = new string('A', 32) }));
        Assert.Equal(HttpStatusCode.BadRequest, await PostAsync(admin, "/api/users/invitations", new { note = " " }));

        var code = await InviteAsync(admin);
        await using (var scope = _panel.Services.CreateAsyncScope())
        {
            Assert.DoesNotContain(code, JsonSerializer.Serialize(await scope.ServiceProvider.GetRequiredService<PanelDb>().Invitations.ToListAsync()), StringComparison.Ordinal);
        }
        Assert.DoesNotContain(code, string.Join(' ', await DiaryAsync()), StringComparison.Ordinal);

        // What goes wrong does not use it up
        var (secret, packed) = await SecretAsync(stranger, code);
        Assert.Equal(HttpStatusCode.BadRequest, await PostAsync(stranger, "/api/join", new { code, account = new { name = "Mod", password = Password, packed, phoneCode = "000000" } }));
        Assert.Equal(HttpStatusCode.BadRequest, await PostAsync(stranger, "/api/join", new { code, account = new { name = "host", password = Password, packed, phoneCode = CodeOf(secret) } }));  // Taken
        Assert.Equal(HttpStatusCode.BadRequest, await PostAsync(stranger, "/api/join", new { code }));
        foreach (var name in new[] { "(daily restart)", new string('x', 33) })
        {
            Assert.Equal(HttpStatusCode.BadRequest, await PostAsync(stranger, "/api/join", new { code, account = new { name, password = Password, packed, phoneCode = CodeOf(secret) } }));
        }
        Assert.Single(await UsersAsync());

        Task<HttpStatusCode> Join(string name) => PostAsync(stranger, "/api/join", new { code, account = new { name, password = Password, packed, phoneCode = CodeOf(secret) } });

        // Two at once
        var both = await Task.WhenAll(Join("Mod"), Join("Mod Two"));
        Assert.Equal((1, 1), (both.Count(status => status == HttpStatusCode.OK), both.Count(status => status == HttpStatusCode.Gone)));
        Assert.Equal(PanelRole.Moderator, (await UsersAsync()).Single(user => user.UserName != "Host").Role);
        Assert.True((await UsersAsync()).All(user => user.TwoFactorEnabled));

        var late = await InviteAsync(admin);
        _clock.Ahead += TimeSpan.FromHours(11);
        Assert.Equal(HttpStatusCode.OK, await GetAsync(admin, "/api/users"));
        Assert.Equal(HttpStatusCode.OK, await PostAsync(stranger, "/api/join/phone", new { code = late }));
        _clock.Ahead += TimeSpan.FromHours(14);
        Assert.Equal(HttpStatusCode.Gone, await PostAsync(stranger, "/api/join/phone", new { code = late }));
    }

    [Fact]
    public async Task A_link_can_be_taken_back()
    {
        using var admin = await SignInAsync();
        var code = await InviteAsync(admin);
        using var stranger = Browse();
        var (secret, packed) = await SecretAsync(stranger, code);
        using var users = JsonDocument.Parse(await TextAsync(admin, "/api/users"));
        var id = users.RootElement.GetProperty("invitations")[0].GetProperty("id").GetInt64();

        Assert.Equal(HttpStatusCode.NoContent, await PostAsync(admin, $"/api/users/invitations/{id}", null, Ours, HttpMethod.Delete));

        Assert.Equal(HttpStatusCode.Gone, await PostAsync(stranger, "/api/join", new { code, account = new { name = "Mod", password = Password, packed, phoneCode = CodeOf(secret) } }));
        Assert.Equal(HttpStatusCode.NotFound, await PostAsync(admin, $"/api/users/invitations/{id}", null, Ours, HttpMethod.Delete));
    }

    [Fact]
    public async Task Whoever_takes_the_database_has_neither_the_phones_secret_nor_the_emergency_codes()
    {
        var codes = new List<string>();
        var secret = await MakeAccountAsync(codes);
        var user = Assert.Single(await UsersAsync());
        await using (var scope = _panel.Services.CreateAsyncScope())
        {
            var db = scope.ServiceProvider.GetRequiredService<PanelDb>();
            AssertHidden(await db.UserTokens.Select(token => token.Value).ToListAsync());

            // As it was before
            await db.UserTokens.Where(token => token.Name == "AuthenticatorKey").ExecuteUpdateAsync(set => set.SetProperty(token => token.Value, secret));
            await db.UserTokens.Where(token => token.Name == "RecoveryCodes").ExecuteUpdateAsync(set => set.SetProperty(token => token.Value, string.Join(';', codes)));
        }
        await using (var scope = _panel.Services.CreateAsyncScope())
        {
            var store = (PanelUserStore)scope.ServiceProvider.GetRequiredService<IUserStore<PanelUser>>();
            Assert.Equal(2, await store.CloseOldOnesAsync(default));
            Assert.Equal(0, await store.CloseOldOnesAsync(default));
            Assert.Equal(10, await store.CountCodesAsync(user, default));
        }
        AssertHidden(Directory.GetFiles(Path.Combine(_folder, "data"), "*", SearchOption.AllDirectories).Select(ReadShared));  // Nor in what SQLite has set free

        using var browser = Browse();
        await PostAsync(browser, "/api/signin", new { name = "Host", password = Password });
        Assert.Equal(HttpStatusCode.NoContent, await PostAsync(browser, "/api/signin/code", new { code = CodeOf(secret) }));

        // Without the other folder the phone is worth nothing, and an emergency code still is
        await using (var scope = _panel.Services.CreateAsyncScope())
        {
            using var other = new PanelUserStore(scope.ServiceProvider.GetRequiredService<PanelDb>(), new Microsoft.AspNetCore.DataProtection.EphemeralDataProtectionProvider(), Microsoft.Extensions.Logging.Abstractions.NullLogger<PanelUserStore>.Instance);
            Assert.Null(await other.GetAuthenticatorKeyAsync(user, default));
            Assert.True(await other.RedeemCodeAsync(user, codes[3], default));
            Assert.False(await other.RedeemCodeAsync(user, codes[3], default));
        }

        void AssertHidden(IEnumerable<string?> texts) => Assert.All(texts, text => Assert.DoesNotContain(codes.Append(secret), one => text!.Contains(one, StringComparison.Ordinal)));
        static string ReadShared(string file)
        {
            using var stream = new FileStream(file, FileMode.Open, FileAccess.Read, FileShare.ReadWrite);
            using var reader = new StreamReader(stream, System.Text.Encoding.Latin1);
            return reader.ReadToEnd();
        }
    }

    [Fact]
    public async Task Over_the_internet_only_the_domain_counts_and_cookies_are_for_https()
    {
        var secret = await MakeAccountAsync();
        using var browser = FromWeb("203.0.113.7");
        Assert.Equal("signin", await StageAsync(browser));
        Assert.Equal(HttpStatusCode.NoContent, await PostAsync(browser, "/api/signin", new { name = "Host", password = Password }, "https://" + Domain));
        using var second = await SendAsync(browser, "/api/signin/code", new { code = CodeOf(secret) }, "https://" + Domain);
        Assert.Equal(HttpStatusCode.NoContent, second.StatusCode);
        var cookie = second.Headers.GetValues("Set-Cookie").Single(one => one.StartsWith("phylum-panel=", StringComparison.Ordinal));
        Assert.Contains("; secure; samesite=strict; httponly", cookie, StringComparison.OrdinalIgnoreCase);
        Assert.Contains("max-age", second.Headers.GetValues("Strict-Transport-Security").Single(), StringComparison.Ordinal);

        // An order from another page, and another name for this port
        Assert.Equal(HttpStatusCode.BadRequest, await PostAsync(browser, "/api/signout", new { }, "http://" + Domain));
        Assert.Equal(HttpStatusCode.BadRequest, await PostAsync(browser, "/api/signout", new { }, "https://evil.example"));
        foreach (var host in new[] { "localhost", "evil.example", Domain + ":8443" })
        {
            using var other = FromWeb("203.0.113.7", host);
            Assert.Equal(HttpStatusCode.BadRequest, await GetAsync(other, "/api/me"));
        }
        // And the domain is none of the names on the server's own computer, whatever somebody there says about where they come from
        using var local = new HttpRequestMessage(HttpMethod.Get, new Uri(_place, "/api/me"));
        local.Headers.Host = Domain;
        local.Headers.Add("X-Forwarded-For", "203.0.113.7");
        using var refused = await browser.SendAsync(local);
        Assert.Equal(HttpStatusCode.BadRequest, refused.StatusCode);
    }

    [Fact]
    public async Task The_first_account_cannot_be_made_over_the_internet()
    {
        using var browser = FromWeb("203.0.113.7");
        Assert.Equal("signin", await StageAsync(browser));
        Assert.Equal(HttpStatusCode.Unauthorized, await GetAsync(browser, "/api/setup"));
        Assert.Equal(HttpStatusCode.Unauthorized, await PostAsync(browser, "/api/setup", new { setupCode = "x" }, "https://" + Domain));
        Assert.Empty(_log.Codes);
    }

    [Fact]
    public async Task Whoever_guesses_over_the_internet_waits_and_the_host_does_not()
    {
        var secret = await MakeAccountAsync();
        using var guesser = FromWeb("2001:db8:1:2::7");
        using var neighbour = FromWeb("2001:db8:1:2:ffff::1");  // The same home
        using var host = FromWeb("198.51.100.3");
        var answers = new List<HttpStatusCode>();
        for (var i = 0; i < 10; ++i)
        {
            answers.Add(await PostAsync(i % 2 == 0 ? guesser : neighbour, "/api/signin", new { name = "Host", password = "wrong wrong wrong" }, "https://" + Domain));
        }
        Assert.Equal((8, 2), (answers.Count(one => one == HttpStatusCode.BadRequest), answers.Count(one => one == HttpStatusCode.TooManyRequests)));
        Assert.Equal(HttpStatusCode.TooManyRequests, await PostAsync(guesser, "/api/join/phone", new { code = "x" }, "https://" + Domain));

        Assert.Equal(HttpStatusCode.NoContent, await PostAsync(host, "/api/signin", new { name = "Host", password = Password }, "https://" + Domain));
        Assert.Equal(HttpStatusCode.NoContent, await PostAsync(host, "/api/signin/code", new { code = CodeOf(secret) }, "https://" + Domain));
        // The same browser again, out of the middle of a crowd from its own home
        for (var i = 0; i < 9; ++i)
        {
            using var crowd = FromWeb("198.51.100.3");
            await PostAsync(crowd, "/api/signin", new { name = "Host", password = "wrong wrong wrong" }, "https://" + Domain);
        }
        Assert.Equal(HttpStatusCode.NoContent, await PostAsync(host, "/api/signin", new { name = "host", password = Password }, "https://" + Domain));
        using var admin = await SignInAsync(secret);
        var code = await InviteAsync(admin);
        Assert.Equal(HttpStatusCode.OK, await PostAsync(guesser, "/api/join/phone", new { code }, "https://" + Domain));  // Whoever has a good link is let through
        _clock.Ahead += TimeSpan.FromMinutes(16);
        Assert.Equal(HttpStatusCode.BadRequest, await PostAsync(guesser, "/api/signin", new { name = "Host", password = "wrong wrong wrong" }, "https://" + Domain));
    }

    [Fact]
    public void Many_callers_together_do_not_get_further()
    {
        var limit = new GuessLimit(_clock);
        var tries = 0;
        for (var minute = 0; minute < 10; ++minute, _clock.Ahead += TimeSpan.FromMinutes(1))
        {
            for (var i = 0; i < 200; ++i)
            {
                tries += limit.MayTry(new IPAddress([10, (byte)minute, (byte)(i / 200), (byte)i]), "Host") ? 1 : 0;
            }
        }
        using (var regular = FromWeb("192.0.2.9"))
        {
            // And a crowd that uses up all tries does not keep out a browser that somebody has signed in with before
            Assert.True(limit.MayTry(IPAddress.Parse("192.0.2.9"), "Host", "the host's own"));
        }
        Assert.Equal(100, tries);  // In an hour, for one account
        Assert.True(limit.MayTry(IPAddress.Parse("10.99.0.1"), "Somebody else"));
        Assert.True(limit.MayTry(IPAddress.Parse("10.99.0.2"), ""));
    }

    [Fact]
    public async Task Commands_go_to_the_door_but_never_the_settings()
    {
        using var browser = await SignInAsync();
        using var done = await SendAsync(browser, "/api/server/command", new { command = "  ban Silver\tGecko,  7 insults\nothers " }, Ours);
        Assert.Contains("done: ban", await done.Content.ReadAsStringAsync(), StringComparison.Ordinal);
        Assert.Equal("ban|Silver|Gecko,|7|insults|others", Assert.Single(_door.Asked));
        Assert.Equal("gave the command: ban Silver Gecko, 7 insults others", (await DiaryAsync())[0]);

        var before = _door.Settings;
        foreach (var command in new[] { "settings", "settings {}", "\tsettings\t{}", "Settings", "", " ", "format the disk", "who \u0001", "who " + new string('x', 400), null })
        {
            Assert.Equal(HttpStatusCode.BadRequest, await PostAsync(browser, "/api/server/command", new { command }));
        }
        Assert.Single(_door.Asked);
        Assert.Same(before, _door.Settings);

        await _door.DisposeAsync();
        Assert.Equal(HttpStatusCode.ServiceUnavailable, await PostAsync(browser, "/api/server/command", new { command = "who" }));
        Assert.Equal(HttpStatusCode.ServiceUnavailable, await GetAsync(browser, "/api/settings"));
    }

    [Fact]
    public async Task An_admin_changes_the_settings_and_it_is_written_down()
    {
        using var browser = await SignInAsync();
        using var changed = await SendAsync(browser, "/api/settings", _door.Settings with { Name = "New", Guests = 8 }, Ours, HttpMethod.Put);
        using var answer = JsonDocument.Parse(await changed.Content.ReadAsStringAsync());

        Assert.True(answer.RootElement.GetProperty("needsRestart").GetBoolean());
        Assert.Equal(("New", 8), (_door.Settings.Name, _door.Settings.Guests));
        Assert.Equal("changed the settings: Name, Guests", (await DiaryAsync())[0]);

        using var wrong = await SendAsync(browser, "/api/settings", _door.Settings with { Guests = 99 }, Ours, HttpMethod.Put);
        Assert.Contains("Guests: 1 to 16", await wrong.Content.ReadAsStringAsync(), StringComparison.Ordinal);
        Assert.Equal(HttpStatusCode.BadRequest, await PostAsync(browser, "/api/settings", _door.Settings, "https://evil.example", HttpMethod.Put));
        Assert.Equal("changed the settings: Name, Guests", (await DiaryAsync())[0]);
    }

    [Fact]
    public async Task The_server_restarts_each_day_and_says_so_before()
    {
        using var admin = await SignInAsync();
        var clock = _panel.Services.GetRequiredService<RestartClock>();
        await clock.LookAsync(default);
        var time = (_clock.GetUtcNow() + TimeSpan.FromMinutes(30)).ToString("HH:mm", CultureInfo.InvariantCulture);
        Assert.Equal(HttpStatusCode.BadRequest, await PostAsync(admin, "/api/restarts", new { isOn = true, time = "25:00", zone = "UTC", warns = true }, Ours, HttpMethod.Put));
        Assert.Equal(HttpStatusCode.BadRequest, await PostAsync(admin, "/api/restarts", new { isOn = true, time, zone = "Middle/Earth", warns = true }, Ours, HttpMethod.Put));
        Assert.Equal(HttpStatusCode.OK, await PostAsync(admin, "/api/restarts", new { isOn = true, time, zone = "UTC", warns = true }, Ours, HttpMethod.Put));
        var next = (await clock.GetAsync(default)).Next!.Value;

        foreach (var left in new[] { 20, 9.9, 9.5, 2.7, 0.9, 0.5 })
        {
            _clock.Ahead += next - TimeSpan.FromMinutes(left) - _clock.GetUtcNow();
            await clock.LookAsync(default);
        }
        Assert.Equal(["say|The server restarts in 10 minutes. You keep your progress.", "say|The server restarts in 3 minutes. You keep your progress.", "say|The server restarts in a minute. You keep your progress."], _door.Asked);
        Assert.Empty(_docker.Asked);
        _clock.Ahead += TimeSpan.FromMinutes(1);
        await clock.LookAsync(default);
        await clock.LookAsync(default);
        await UntilAsync(() => Task.FromResult(_docker.Asked.Contains("start door")));
        Assert.Equal("restarted the server", (await DiaryAsync())[0]);
        Assert.Equal(next.AddDays(1), (await clock.GetAsync(default)).Next);

        // A computer that slept through it does not do it in the middle of the day
        _docker.Asked.Clear();
        _clock.Ahead += TimeSpan.FromHours(30);
        await clock.LookAsync(default);
        Assert.Empty(_docker.Asked);
        Assert.True((await clock.GetAsync(default)).Next > _clock.GetUtcNow());
    }

    [Theory]
    [InlineData("2027-01-10T12:00Z", "04:30", "Europe/Belgrade", "2027-01-11T03:30Z")]
    [InlineData("2027-07-10T12:00Z", "04:30", "Europe/Belgrade", "2027-07-11T02:30Z")]
    [InlineData("2027-03-27T12:00Z", "02:30", "Europe/Belgrade", "2027-03-28T01:30Z")]  // There is no 02:30 that night
    [InlineData("2027-01-10T03:29Z", "04:30", "Europe/Belgrade", "2027-01-10T03:30Z")]
    [InlineData("2027-01-10T03:30Z", "04:30", "Europe/Belgrade", "2027-01-11T03:30Z")]
    [InlineData("2027-01-10T23:30Z", "09:00", "Asia/Tokyo", "2027-01-11T00:00Z")]
    public void The_time_is_that_of_the_host(string now, string time, string zone, string next)
    {
        Assert.Equal(DateTimeOffset.Parse(next, CultureInfo.InvariantCulture), new RestartPlan(true, time, zone, true).NextAfter(DateTimeOffset.Parse(now, CultureInfo.InvariantCulture)));
    }

    [Fact]
    public async Task An_admin_says_how_many_fleets_run_and_it_counts_from_the_next_restart()
    {
        using var admin = await SignInAsync();
        Assert.Equal("{\"prepared\":2,\"running\":2,\"wanted\":2,\"memoryEach\":1000}", await TextAsync(admin, "/api/fleets"));
        foreach (var wrong in (int[])[0, 3, -1])
        {
            Assert.Equal(HttpStatusCode.BadRequest, await PostAsync(admin, "/api/fleets", new { count = wrong }, Ours, HttpMethod.Put));
        }
        Assert.Equal(HttpStatusCode.OK, await PostAsync(admin, "/api/fleets", new { count = 1 }, Ours, HttpMethod.Put));
        Assert.Contains("\"running\":2,\"wanted\":1", await TextAsync(admin, "/api/fleets"), StringComparison.Ordinal);
        Assert.Empty(_docker.Asked);  // Nobody loses their game by that
        Assert.Equal("set the number of fleets to 1", (await DiaryAsync())[0]);

        Assert.Equal(HttpStatusCode.Accepted, await PostAsync(admin, "/api/server/Restart", new { }));
        await UntilAsync(() => Task.FromResult(_docker.Asked.Contains("start door")));
        Assert.Contains("start fleet-1", _docker.Asked);
        Assert.DoesNotContain("start fleet-2", _docker.Asked);

        using var moderator = await JoinAsync(await InviteAsync(admin));
        Assert.Equal(HttpStatusCode.Forbidden, await GetAsync(moderator, "/api/fleets"));

    }

    [Fact]
    public async Task Going_back_to_a_backup_restarts_the_server_or_changes_nothing()
    {
        using var admin = await SignInAsync();
        using var moderator = await JoinAsync(await InviteAsync(admin));
        Assert.Equal(HttpStatusCode.Forbidden, await GetAsync(moderator, "/api/backups"));
        Assert.Equal(HttpStatusCode.Forbidden, await PostAsync(moderator, "/api/backups", new { }));
        Assert.Equal(HttpStatusCode.Forbidden, await PostAsync(moderator, "/api/backups/one.zip/restore", new { }));
        Assert.Empty(_door.Asked);

        Assert.Contains("\"name\":\"one.zip\"", await TextAsync(admin, "/api/backups"), StringComparison.Ordinal);
        Assert.Equal(HttpStatusCode.OK, await PostAsync(admin, "/api/backups", new { }));
        Assert.Equal(HttpStatusCode.Conflict, await PostAsync(admin, "/api/backups/wrong.zip/restore", new { }));
        Assert.Empty(_docker.Asked);
        _door.Asked.Clear();
        var release = new TaskCompletionSource();
        _docker.Slow = release.Task;
        Assert.Equal(HttpStatusCode.Accepted, await PostAsync(admin, "/api/server/Restart", new { }));

        // The switch is busy, so the door does not even hear of it
        Assert.Equal(HttpStatusCode.Conflict, await PostAsync(admin, "/api/backups/one.zip/restore", new { }));
        Assert.Empty(_door.Asked);
        release.SetResult();
        await UntilAsync(async () => await PostAsync(admin, "/api/backups/one.zip/restore", new { }) == HttpStatusCode.Accepted);
        Assert.Equal("went back to the backup one.zip", (await DiaryAsync())[0]);
    }

    [Fact]
    public async Task Pictures_and_names_come_from_one_folder_and_nothing_else_does()
    {
        using var admin = await SignInAsync();
        Assert.Equal(HttpStatusCode.NotFound, await GetAsync(admin, "/api/catalogue"));  // As with a host who has not brought them
        foreach (var folder in new[] { "heroes", "items" })
        {
            Directory.CreateDirectory(Path.Combine(_folder, "pictures", folder));
            await File.WriteAllTextAsync(Path.Combine(_folder, "pictures", folder, "7.png"), $"a picture of {folder}");
        }
        await File.WriteAllTextAsync(Path.Combine(_folder, "pictures", "catalogue.json"), "{}");

        Assert.Equal("{}", await TextAsync(admin, "/api/catalogue"));
        Assert.Equal("a picture of heroes", await TextAsync(admin, "/api/catalogue/heroes/7"));
        Assert.Equal("a picture of items", await TextAsync(admin, "/api/catalogue/items/7"));
        foreach (var wrong in new[] { "heroes/8", "heroes/..%2Fcatalogue.json", "heroes/-7", "items/7.png", "items/..%2F..%2Fdata%2Fpanel.db" })
        {
            Assert.NotEqual(HttpStatusCode.OK, await GetAsync(admin, $"/api/catalogue/{wrong}"));
        }
        Assert.Contains("\"heroes\":[{\"name\":\"Blitz Alpha\",\"isInSquad\":true}]", await TextAsync(admin, "/api/players/Silver%20Gecko/belongings"), StringComparison.Ordinal);
    }

    [Fact]
    public async Task The_players_are_shown_to_moderators_too()
    {
        using var admin = await SignInAsync();
        using var moderator = await JoinAsync(await InviteAsync(admin));
        Assert.Contains("\"fleet\":\"Alpha\"", await TextAsync(moderator, "/api/players?search=si%09%22x&filter=Banned&sort=Level&descending=false&page=2"), StringComparison.Ordinal);
        Assert.Equal(new PlayersQuestion("si\t\"x", PlayerFilter.Banned, PlayerSort.Level, false, 2), JsonSerializer.Deserialize(Assert.Single(_door.Asked).Split('|')[1], DeskJson.Default.PlayersQuestion));
        _door.Asked.Clear();
        Assert.Equal(HttpStatusCode.BadRequest, await GetAsync(moderator, "/api/players?filter=Everybody"));
        Assert.Contains("\"by\":\"Mia\"", await TextAsync(moderator, "/api/players/Silver%20Gecko"), StringComparison.Ordinal);
        Assert.StartsWith("moderator ", _door.Asker, StringComparison.Ordinal);  // The door decides by that what they may see
        Assert.Equal(HttpStatusCode.NotFound, await GetAsync(moderator, "/api/players/Nobody"));
        await TextAsync(admin, "/api/players/Silver%20Gecko");
        Assert.StartsWith("admin ", _door.Asker, StringComparison.Ordinal);
        Assert.Contains("\"dna\":70", await TextAsync(moderator, "/api/players/Silver%20Gecko/earlier"), StringComparison.Ordinal);
        await TextAsync(moderator, "/api/players/x%0Asettings%09%7B%7D/earlier");
        Assert.Equal(["earlier-data|Silver Gecko", "earlier-data|xsettings{}"], _door.Asked);  // Never an order of its own
        Assert.Equal(HttpStatusCode.Forbidden, await GetAsync(moderator, "/api/server/log/door"));  // It tells who was online when
        Assert.Equal(HttpStatusCode.Forbidden, await GetAsync(moderator, "/api/restarts"));
        Assert.Equal(HttpStatusCode.Forbidden, await GetAsync(moderator, "/api/settings/rules"));
        Assert.Contains("\"name\":\"EnemyHealth\",\"kind\":\"Number\",\"usual\":\"1\",\"least\":0.1", await TextAsync(admin, "/api/settings/rules"), StringComparison.Ordinal);
    }

    [Fact]
    public async Task The_account_from_before_there_were_moderators_is_an_admin()
    {
        var file = Path.Combine(_folder, "old.db");
        await using var db = new PanelDb(new DbContextOptionsBuilder<PanelDb>().UseSqlite($"Data Source={file};Pooling=False").Options);
        await db.GetService<IMigrator>().MigrateAsync("First");
        await db.Database.ExecuteSqlAsync($"INSERT INTO AspNetUsers (Id, UserName, EmailConfirmed, PhoneNumberConfirmed, TwoFactorEnabled, LockoutEnabled, AccessFailedCount) VALUES ('1', 'Host', 0, 0, 1, 1, 0)");

        await db.Database.MigrateAsync();

        Assert.Equal(PanelRole.Admin, (await db.Users.SingleAsync()).Role);
    }

    [Fact]
    public async Task An_emergency_code_works_once()
    {
        var codes = new List<string>();
        await MakeAccountAsync(codes);
        Assert.Equal(10, codes.Count);
        foreach (var expected in new[] { HttpStatusCode.NoContent, HttpStatusCode.BadRequest })
        {
            using var browser = Browse();
            await PostAsync(browser, "/api/signin", new { name = "Host", password = Password });
            Assert.Equal(expected, await PostAsync(browser, "/api/signin/code", new { code = codes[0].ToLowerInvariant() }));
        }
        Assert.Equal("signed in with an emergency code", (await DiaryAsync())[0]);
    }

    /// <summary>Those of the last browser.</summary>
    private CookieContainer _cookies = new();

    private HttpClient Browse() => new(new HttpClientHandler { AllowAutoRedirect = false, CookieContainer = _cookies = new CookieContainer() }) { BaseAddress = _place };

    /// <summary>As Caddy passes somebody on. What they themselves say about where they come from stands in front.</summary>
    private HttpClient FromWeb(string address, string host = Domain)
    {
        var browser = new HttpClient(new CookiesOfATest()) { BaseAddress = _web };
        browser.DefaultRequestHeaders.Host = host;
        browser.DefaultRequestHeaders.Add("X-Forwarded-For", "127.0.0.1, " + address);
        return browser;
    }

    /// <returns>The code in the link.</returns>
    private async Task<string> InviteAsync(HttpClient admin)
    {
        using var answer = await SendAsync(admin, "/api/users/invitations", new { note = "a friend" }, Ours);
        return JsonDocument.Parse(await answer.Content.ReadAsStringAsync()).RootElement.GetProperty("code").GetString()!;
    }

    /// <returns>The new moderator, signed in.</returns>
    private async Task<HttpClient> JoinAsync(string code)
    {
        var browser = Browse();
        var (secret, packed) = await SecretAsync(browser, code);
        Assert.Equal(HttpStatusCode.OK, await PostAsync(browser, "/api/join", new { code, account = new { name = "Mod", password = Password, packed, phoneCode = CodeOf(secret) } }));
        Assert.Equal("signin", await StageAsync(browser));  // The link alone lets nobody in
        await PostAsync(browser, "/api/signin", new { name = "Mod", password = Password });
        Assert.Equal(HttpStatusCode.NoContent, await PostAsync(browser, "/api/signin/code", new { code = CodeOf(secret) }));
        return browser;
    }

    private static async Task<string?> RoleAsync(HttpClient browser)
    {
        using var me = JsonDocument.Parse(await TextAsync(browser, "/api/me"));
        return me.RootElement.GetProperty("role").GetString();
    }

    private async Task<HttpClient> SignInAsync(string? known = null)
    {
        var secret = known ?? await MakeAccountAsync();
        var browser = Browse();
        await PostAsync(browser, "/api/signin", new { name = "Host", password = Password });
        Assert.Equal(HttpStatusCode.NoContent, await PostAsync(browser, "/api/signin/code", new { code = CodeOf(secret, known is null ? 0 : 1) }));
        return browser;
    }

    /// <returns>The phone's secret.</returns>
    private async Task<string> MakeAccountAsync(List<string>? emergencyCodes = null)
    {
        using var browser = Browse();
        var (secret, packed) = await SecretAsync(browser);
        using var answer = await SendAsync(browser, "/api/setup", new { setupCode = _log.Codes[^1], account = new { name = "Host", password = Password, packed, phoneCode = CodeOf(secret) } }, Ours);
        Assert.Equal(HttpStatusCode.OK, answer.StatusCode);
        emergencyCodes?.AddRange((await answer.Content.ReadFromJsonAsync<string[]>())!);
        return secret;
    }

    /// <param name="code">From a link. Null: for the first account.</param>
    private async Task<(string Secret, string Packed)> SecretAsync(HttpClient browser, string? code = null)
    {
        using var answer = code is null ? await browser.GetAsync(new Uri("/api/setup", UriKind.Relative)) : await SendAsync(browser, "/api/join/phone", new { code }, Ours);
        using var phone = JsonDocument.Parse(await answer.Content.ReadAsStringAsync());
        return (phone.RootElement.GetProperty("secret").GetString()!.Replace(" ", "", StringComparison.Ordinal), phone.RootElement.GetProperty("packed").GetString()!);
    }

    /// <summary>How a browser names our own page.</summary>
    private string Ours => _place.GetLeftPart(UriPartial.Authority);

    private Task<HttpStatusCode> PostAsync(HttpClient browser, string place, object form) => PostAsync(browser, place, form, Ours);

    private static async Task<HttpStatusCode> PostAsync(HttpClient browser, string place, object? form, string? from, HttpMethod? method = null)
    {
        using var answer = await SendAsync(browser, place, form, from, method);
        return answer.StatusCode;
    }

    private static async Task<HttpResponseMessage> SendAsync(HttpClient browser, string place, object? form, string? from, HttpMethod? method = null)
    {
        using var request = new HttpRequestMessage(method ?? HttpMethod.Post, place) { Content = form is null ? null : JsonContent.Create(form) };
        if (from is not null)
        {
            request.Headers.Add("Origin", from);
        }
        return await browser.SendAsync(request);
    }

    private static async Task<HttpStatusCode> GetAsync(HttpClient browser, string place)
    {
        using var answer = await browser.GetAsync(new Uri(place, UriKind.Relative));
        return answer.StatusCode;
    }

    private static async Task<string?> StageAsync(HttpClient browser)
    {
        using var me = JsonDocument.Parse(await TextAsync(browser, "/api/me"));
        return me.RootElement.GetProperty("stage").GetString();
    }

    private static async Task<string> TextAsync(HttpClient browser, string place)
    {
        using var answer = await browser.GetAsync(new Uri(place, UriKind.Relative));
        return await answer.Content.ReadAsStringAsync();
    }

    private static async Task<JsonElement> StatusAsync(HttpClient browser)
    {
        using var status = JsonDocument.Parse(await TextAsync(browser, "/api/server"));
        return status.RootElement.Clone();
    }

    private static async Task UntilAsync(Func<Task<bool>> isSo)
    {
        for (var i = 0; !await isSo(); ++i)
        {
            Assert.True(i < 300, "It took too long.");
            await Task.Delay(50);
        }
    }

    private async Task<List<PanelUser>> UsersAsync()
    {
        await using var scope = _panel.Services.CreateAsyncScope();
        return await scope.ServiceProvider.GetRequiredService<PanelDb>().Users.AsNoTracking().ToListAsync();
    }

    private async Task<List<string>> DiaryAsync()
    {
        await using var scope = _panel.Services.CreateAsyncScope();
        return await scope.ServiceProvider.GetRequiredService<PanelDb>().Diary.OrderByDescending(entry => entry.Id).Select(entry => entry.What).ToListAsync();
    }

    /// <param name="ahead">So many half minutes from now.</param>
    /// <summary>What an app on a phone makes of it (RFC 6238).</summary>
    private static string CodeOf(string secret, int ahead = 0)
    {
        var bits = string.Concat(secret.Select(letter => Convert.ToString("ABCDEFGHIJKLMNOPQRSTUVWXYZ234567".IndexOf(letter, StringComparison.Ordinal), 2).PadLeft(5, '0')));
        var key = bits.Chunk(8).Where(part => part.Length == 8).Select(part => Convert.ToByte(new string(part), 2)).ToArray();
        var time = new byte[8];
        BinaryPrimitives.WriteInt64BigEndian(time, DateTimeOffset.UtcNow.ToUnixTimeSeconds() / 30 + ahead);
#pragma warning disable CA5350  // The standard for these codes
        var hash = HMACSHA1.HashData(key, time);
#pragma warning restore CA5350
        var number = BinaryPrimitives.ReadInt32BigEndian(hash.AsSpan(hash[^1] & 15)) & int.MaxValue;
        return (number % 1_000_000).ToString("D6", CultureInfo.InvariantCulture);
    }

    /// <summary>A browser has them from an HTTPS page. Between Caddy and the panel it is HTTP, and .NET would not send them there.</summary>
    private sealed class CookiesOfATest() : DelegatingHandler(new HttpClientHandler { AllowAutoRedirect = false, UseCookies = false })
    {
        private readonly Dictionary<string, string> _all = [];

        protected override async Task<HttpResponseMessage> SendAsync(HttpRequestMessage request, CancellationToken cancellationToken)
        {
            if (_all.Count > 0)
            {
                request.Headers.Add("Cookie", string.Join("; ", _all.Select(one => $"{one.Key}={one.Value}")));
            }
            var answer = await base.SendAsync(request, cancellationToken);
            foreach (var cookie in answer.Headers.TryGetValues("Set-Cookie", out var set) ? set : [])
            {
                var (name, value) = cookie.Split(';')[0].Split('=', 2) is [var left, var right] ? (left, right) : throw new FormatException(cookie);
                _all[name] = value;
            }
            return answer;
        }
    }

    /// <summary>Goes as the real one does, and can be turned forward.</summary>
    private sealed class ClockOfATest : TimeProvider
    {
        public TimeSpan Ahead { get; set; }

        public override DateTimeOffset GetUtcNow() => base.GetUtcNow() + Ahead;
    }

    /// <summary>Reads the setup codes as the host does.</summary>
    private sealed class LogOfATest : ILoggerProvider, ILogger
    {
        public List<string> Codes { get; } = [];

        public ILogger CreateLogger(string categoryName) => this;

        public IDisposable? BeginScope<TState>(TState state) where TState : notnull => null;

        public bool IsEnabled(LogLevel logLevel) => true;

        public void Log<TState>(LogLevel logLevel, EventId eventId, TState state, Exception? exception, Func<TState, Exception?, string> formatter)
        {
            if (formatter(state, exception).Split("with this code: ") is [_, var code])
            {
                Codes.Add(code);
            }
        }

        public void Dispose()
        {
        }
    }
}
