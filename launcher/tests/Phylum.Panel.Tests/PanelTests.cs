using System.Buffers.Binary;
using System.Globalization;
using System.Net;
using System.Net.Http.Json;
using System.Security.Cryptography;
using System.Text.Json;
using Microsoft.AspNetCore.Builder;
using Microsoft.EntityFrameworkCore;
using Microsoft.Extensions.DependencyInjection;
using Microsoft.Extensions.Logging;
using Phylum.Panel.Accounts;
using Phylum.Switch;

namespace Phylum.Panel.Tests;

/// <summary>The panel and the switch as they run, with a stand-in for Docker. The tests do what a browser does.</summary>
public sealed class PanelTests : IAsyncLifetime, IDisposable
{
    private const string Password = "moss lantern 42";

    private readonly string _folder = Directory.CreateTempSubdirectory("phylum-panel-").FullName;
    private readonly LogOfATest _log = new();
    private DockerOfATest _docker = null!;
    private Docker _line = null!;
    private WebApplication _switch = null!, _panel = null!;
    private Uri _place = null!;

    public async Task InitializeAsync()
    {
        var (docker, place) = (Path.Combine(_folder, "docker.sock"), Path.Combine(_folder, "run", "switch.sock"));
        _docker = new DockerOfATest(docker);
        _line = new Docker(docker);
        _switch = SwitchProgram.Build(place, _line, "ours");
        await _switch.StartAsync();
        _panel = await PanelApp.BuildAsync(new PanelSettings(Path.Combine(_folder, "data"), place, IPAddress.Loopback, 0));
        _panel.Services.GetRequiredService<ILoggerFactory>().AddProvider(_log);
        await _panel.StartAsync();
        _place = new Uri(_panel.Urls.Single());
    }

    public async Task DisposeAsync()
    {
        await _panel.DisposeAsync();
        await _switch.DisposeAsync();
        await _docker.DisposeAsync();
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
        string[] places = ["/api/server", "/api/server/log/door", "/api/server/hour", "/api/diary", "/api/not-there"], orders = ["/api/server/Stop", "/api/server/Start", "/api/server/Restart"];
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
            PostAsync(browser, "/api/setup", new { setupCode, name = "Host", password, packed = sealedSecret ?? packed, phoneCode = phoneCode ?? CodeOf(secret) });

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
        Assert.True(Assert.Single(await UsersAsync()).TwoFactorEnabled);

        Assert.Equal(HttpStatusCode.Unauthorized, await GetAsync(browser, "/api/setup"));
        Assert.Equal(HttpStatusCode.Unauthorized, await SetUp(_log.Codes[^1]));
        Assert.Single(await UsersAsync());
    }

    [Fact]
    public async Task Guessing_closes_the_account_for_a_while()
    {
        await MakeAccountAsync();
        using var browser = Browse();
        for (var i = 0; i < 5; ++i)
        {
            Assert.Equal(HttpStatusCode.BadRequest, await PostAsync(browser, "/api/signin", new { name = "Host", password = "wrong wrong wrong" }));
        }

        Assert.Equal(HttpStatusCode.BadRequest, await PostAsync(browser, "/api/signin", new { name = "Host", password = Password }));  // Nor does the right one help now
        await using var scope = _panel.Services.CreateAsyncScope();
        await scope.ServiceProvider.GetRequiredService<PanelDb>().Users.ExecuteUpdateAsync(set => set.SetProperty(user => user.LockoutEnd, (DateTimeOffset?)null));
        for (var i = 0; i < 5; ++i)  // The phone's codes neither, though the password is right each time
        {
            Assert.Equal(HttpStatusCode.NoContent, await PostAsync(browser, "/api/signin", new { name = "Host", password = Password }));
            Assert.Equal(HttpStatusCode.BadRequest, await PostAsync(browser, "/api/signin/code", new { code = "000000" }));
        }
        Assert.Equal(HttpStatusCode.BadRequest, await PostAsync(browser, "/api/signin", new { name = "Host", password = Password }));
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

    private HttpClient Browse() => new(new HttpClientHandler { AllowAutoRedirect = false, CookieContainer = new CookieContainer() }) { BaseAddress = _place };

    private async Task<HttpClient> SignInAsync()
    {
        var secret = await MakeAccountAsync();
        var browser = Browse();
        await PostAsync(browser, "/api/signin", new { name = "Host", password = Password });
        Assert.Equal(HttpStatusCode.NoContent, await PostAsync(browser, "/api/signin/code", new { code = CodeOf(secret) }));
        return browser;
    }

    /// <returns>The phone's secret.</returns>
    private async Task<string> MakeAccountAsync(List<string>? emergencyCodes = null)
    {
        using var browser = Browse();
        var (secret, packed) = await SecretAsync(browser);
        using var answer = await SendAsync(browser, "/api/setup", new { setupCode = _log.Codes[^1], name = "Host", password = Password, packed, phoneCode = CodeOf(secret) }, Ours);
        Assert.Equal(HttpStatusCode.OK, answer.StatusCode);
        emergencyCodes?.AddRange((await answer.Content.ReadFromJsonAsync<string[]>())!);
        return secret;
    }

    private static async Task<(string Secret, string Packed)> SecretAsync(HttpClient browser)
    {
        using var phone = JsonDocument.Parse(await TextAsync(browser, "/api/setup"));
        return (phone.RootElement.GetProperty("secret").GetString()!.Replace(" ", "", StringComparison.Ordinal), phone.RootElement.GetProperty("packed").GetString()!);
    }

    /// <summary>How a browser names our own page.</summary>
    private string Ours => _place.GetLeftPart(UriPartial.Authority);

    private Task<HttpStatusCode> PostAsync(HttpClient browser, string place, object form) => PostAsync(browser, place, form, Ours);

    private static async Task<HttpStatusCode> PostAsync(HttpClient browser, string place, object form, string? from)
    {
        using var answer = await SendAsync(browser, place, form, from);
        return answer.StatusCode;
    }

    private static async Task<HttpResponseMessage> SendAsync(HttpClient browser, string place, object form, string? from)
    {
        using var request = new HttpRequestMessage(HttpMethod.Post, place) { Content = JsonContent.Create(form) };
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

    /// <summary>What an app on a phone makes of it (RFC 6238).</summary>
    private static string CodeOf(string secret)
    {
        var bits = string.Concat(secret.Select(letter => Convert.ToString("ABCDEFGHIJKLMNOPQRSTUVWXYZ234567".IndexOf(letter, StringComparison.Ordinal), 2).PadLeft(5, '0')));
        var key = bits.Chunk(8).Where(part => part.Length == 8).Select(part => Convert.ToByte(new string(part), 2)).ToArray();
        var time = new byte[8];
        BinaryPrimitives.WriteInt64BigEndian(time, DateTimeOffset.UtcNow.ToUnixTimeSeconds() / 30);
#pragma warning disable CA5350  // The standard for these codes
        var hash = HMACSHA1.HashData(key, time);
#pragma warning restore CA5350
        var number = BinaryPrimitives.ReadInt32BigEndian(hash.AsSpan(hash[^1] & 15)) & int.MaxValue;
        return (number % 1_000_000).ToString("D6", CultureInfo.InvariantCulture);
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
