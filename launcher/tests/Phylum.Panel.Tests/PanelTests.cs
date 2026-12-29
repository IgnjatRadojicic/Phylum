using System.Buffers.Binary;
using System.Globalization;
using System.Net;
using System.Security.Cryptography;
using System.Text.Json;
using System.Text.RegularExpressions;
using Microsoft.AspNetCore.Builder;
using Microsoft.EntityFrameworkCore;
using Microsoft.Extensions.DependencyInjection;
using Microsoft.Extensions.Logging;
using Phylum.Panel.Accounts;
using Phylum.Switch;

namespace Phylum.Panel.Tests;

/// <summary>The panel and the switch as they run, with a stand-in for Docker. The tests do what a browser does.</summary>
public sealed partial class PanelTests : IAsyncLifetime, IDisposable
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
        using var stranger = Browse();
        foreach (var place in new[] { "/", "/diary", "/live/status", "/live/log/door", "/live/hour" })
        {
            using var answer = await stranger.GetAsync(new Uri(place, UriKind.Relative));
            Assert.StartsWith("/signin", new Uri(_place, answer.Headers.Location!).AbsolutePath, StringComparison.Ordinal);
        }
        var secret = await MakeAccountAsync();

        using var half = Browse();
        Assert.Equal("/signin/code", await PostAsync(half, "/signin", ("name", "Host"), ("password", Password)));
        Assert.Equal("/signin", await PlaceAsync(half, "/live/status"));
        Assert.Equal("/signin", await PlaceAsync(half, "/"));
        Assert.Null(await PostAsync(half, "/signin/code", ("code", "000000")));  // Stays where it is
        Assert.Equal("/", await PostAsync(half, "/signin/code", ("code", CodeOf(secret))));
        Assert.Null(await PlaceAsync(half, "/"));
        Assert.Null(await PlaceAsync(half, "/live/status"));

        Assert.Equal("/signin", await PostAsync(half, "/signout", from: "/"));
        Assert.Equal("/signin", await PlaceAsync(half, "/"));
        Assert.Empty(_docker.Asked);
    }

    [Fact]
    public async Task The_first_account_needs_the_code_from_the_log_and_the_phone_and_there_is_no_second()
    {
        using var browser = Browse();
        var page = await TextAsync(browser, "/setup");
        var secret = SecretIn(page);
        var code = _log.Codes.Single();
        var fields = new (string, string)[] { ("name", "Host"), ("password", Password), ("packed", FieldIn(page, "packed")) };

        Assert.Null(await PostAsync(browser, "/setup", [("setupCode", "ABCD-EFGH-JKLM"), ("phoneCode", CodeOf(secret)), .. fields]));
        Assert.Null(await PostAsync(browser, "/setup", [("setupCode", code), ("phoneCode", "000000"), .. fields]));
        Assert.Null(await PostAsync(browser, "/setup", [("setupCode", code), ("phoneCode", CodeOf(secret)), ("name", "Host"), ("password", "short"), ("packed", FieldIn(page, "packed"))]));
        Assert.Empty(await UsersAsync());  // Not even half of one

        for (var i = 0; i < 4; ++i)
        {
            await PostAsync(browser, "/setup", [("setupCode", "ABCD-EFGH-JKLM"), ("phoneCode", CodeOf(secret)), .. fields]);
        }
        Assert.Equal(2, _log.Codes.Count);  // Whoever guesses has to begin anew
        await PostAsync(browser, "/setup", [("setupCode", code), ("phoneCode", CodeOf(secret)), .. fields]);
        Assert.Empty(await UsersAsync());
        await PostAsync(browser, "/setup", [("setupCode", _log.Codes[^1]), ("phoneCode", CodeOf(secret)), .. fields]);
        Assert.True(Assert.Single(await UsersAsync()).TwoFactorEnabled);

        Assert.Equal("/signin", await PlaceAsync(browser, "/setup"));
        using var other = Browse();
        Assert.Equal("/signin", await PostAsync(other, "/setup", [("setupCode", _log.Codes[^1]), ("phoneCode", CodeOf(secret)), .. fields], from: "/signin"));
        Assert.Single(await UsersAsync());
    }

    [Fact]
    public async Task Guessing_closes_the_account_for_a_while()
    {
        var secret = await MakeAccountAsync();
        using var browser = Browse();
        for (var i = 0; i < 5; ++i)
        {
            Assert.Null(await PostAsync(browser, "/signin", ("name", "Host"), ("password", "wrong wrong wrong")));
        }

        Assert.Null(await PostAsync(browser, "/signin", ("name", "Host"), ("password", Password)));  // Nor does the right one help now
        await using var scope = _panel.Services.CreateAsyncScope();
        await scope.ServiceProvider.GetRequiredService<PanelDb>().Users.ExecuteUpdateAsync(set => set.SetProperty(user => user.LockoutEnd, (DateTimeOffset?)null));
        for (var i = 0; i < 5; ++i)  // The phone's codes neither, though the password is right each time
        {
            Assert.Equal("/signin/code", await PostAsync(browser, "/signin", ("name", "Host"), ("password", Password)));
            Assert.Null(await PostAsync(browser, "/signin/code", ("code", "000000")));
        }
        Assert.Null(await PostAsync(browser, "/signin", ("name", "Host"), ("password", Password)));
        Assert.NotEmpty(secret);
    }

    [Fact]
    public async Task The_server_goes_off_and_on_in_the_right_order_and_it_is_written_down()
    {
        using var browser = await SignInAsync();
        var release = new TaskCompletionSource();
        _docker.Slow = release.Task;

        Assert.Equal("/", await PostAsync(browser, "/", ("act", "Stop")));
        await UntilAsync(async () => (await StatusAsync(browser)).GetProperty("doing").GetString() == "Stop");
        Assert.Null(await PostAsync(browser, "/", ("act", "Start")));  // One after the other
        Assert.Equal(["stop door"], _docker.Asked);  // Everybody's progress comes back before a fleet ends
        release.SetResult();
        await UntilAsync(async () => (await StatusAsync(browser)).GetProperty("services").EnumerateArray().All(one => !one.GetProperty("isRunning").GetBoolean()));
        await UntilAsync(async () => (await StatusAsync(browser)).GetProperty("doing").ValueKind == JsonValueKind.Null);
        Assert.Equal(["stop door", "stop fleet-1", "stop fleet-2"], _docker.Asked.Order(StringComparer.Ordinal));
        Assert.True(_docker.Running["panel"] && _docker.Running["switch"]);  // They are what turns it on again

        _docker.Asked.Clear();
        Assert.Equal("/", await PostAsync(browser, "/", ("act", "Start")));
        await UntilAsync(() => Task.FromResult(_docker.Running["door"]));
        Assert.Equal("start door", _docker.Asked.Last());
        Assert.Equal(["started the server", "stopped the server", "signed in", "made the first account"], await DiaryAsync());
    }

    [Fact]
    public async Task What_docker_cannot_do_is_told()
    {
        using var browser = await SignInAsync();
        _docker.IsBroken = true;

        Assert.Equal("/", await PostAsync(browser, "/", ("act", "Restart")));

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

        using var answer = await browser.GetAsync(new Uri($"/live/log/{service}", UriKind.Relative));

        Assert.Equal(HttpStatusCode.NotFound, answer.StatusCode);
        Assert.Empty(_docker.Asked);
    }

    [Fact]
    public async Task A_log_comes_without_tricks_and_each_line_once()
    {
        using var browser = await SignInAsync();

        using var first = JsonDocument.Parse(await TextAsync(browser, "/live/log/fleet-1"));

        Assert.Equal(["hello", "[31mred <b>"], first.RootElement.GetProperty("lines").EnumerateArray().Select(line => line.GetProperty("text").GetString()));
        var next = first.RootElement.GetProperty("next").GetString()!;
        await TextAsync(browser, $"/live/log/fleet-1?after={next}");
        await TextAsync(browser, "/live/log/fleet-1?after=0%26tail%3Dall");  // Nothing else gets through to Docker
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
        using var renamed = new HttpRequestMessage(HttpMethod.Get, "/");
        renamed.Headers.Host = "evil.example";
        using var refused = await browser.SendAsync(renamed);
        Assert.Equal(HttpStatusCode.BadRequest, refused.StatusCode);

        // A form of theirs, without what only our pages know
        using var form = new FormUrlEncodedContent([new("act", "Stop")]);
        using var forged = await browser.PostAsync(new Uri("/", UriKind.Relative), form);
        Assert.Equal(HttpStatusCode.BadRequest, forged.StatusCode);
        Assert.Empty(_docker.Asked);

        using var page = await browser.GetAsync(new Uri("/", UriKind.Relative));
        Assert.Contains("frame-ancestors 'none'", page.Headers.GetValues("Content-Security-Policy").Single(), StringComparison.Ordinal);
        Assert.Contains("script-src 'self';", page.Headers.GetValues("Content-Security-Policy").Single(), StringComparison.Ordinal);
    }

    [Fact]
    public async Task An_emergency_code_works_once()
    {
        var codes = new List<string>();
        await MakeAccountAsync(codes);
        Assert.Equal(10, codes.Count);
        foreach (var expected in new[] { "/", null })
        {
            using var browser = Browse();
            await PostAsync(browser, "/signin", ("name", "Host"), ("password", Password));
            Assert.Equal(expected, await PostAsync(browser, "/signin/code", ("code", codes[0].ToLowerInvariant())));
        }
        Assert.Equal("signed in with an emergency code", (await DiaryAsync())[0]);
    }

    private HttpClient Browse() => new(new HttpClientHandler { AllowAutoRedirect = false, CookieContainer = new CookieContainer() }) { BaseAddress = _place };

    private async Task<HttpClient> SignInAsync()
    {
        var secret = await MakeAccountAsync();
        var browser = Browse();
        await PostAsync(browser, "/signin", ("name", "Host"), ("password", Password));
        Assert.Equal("/", await PostAsync(browser, "/signin/code", ("code", CodeOf(secret))));
        return browser;
    }

    /// <returns>The phone's secret.</returns>
    private async Task<string> MakeAccountAsync(List<string>? emergencyCodes = null)
    {
        using var browser = Browse();
        var page = await TextAsync(browser, "/setup");
        var secret = SecretIn(page);
        using var form = Form(page, ("setupCode", _log.Codes[^1]), ("name", "Host"), ("password", Password), ("packed", FieldIn(page, "packed")), ("phoneCode", CodeOf(secret)));
        using var answer = await browser.PostAsync(new Uri("/setup", UriKind.Relative), form);
        var text = await answer.Content.ReadAsStringAsync();
        Assert.Contains("Keep these codes", text, StringComparison.Ordinal);
        emergencyCodes?.AddRange(ListItem().Matches(text).Select(item => item.Groups[1].Value));
        return secret;
    }

    private Task<string?> PostAsync(HttpClient browser, string place, params (string, string)[] fields) => PostAsync(browser, place, fields, from: place);

    /// <param name="from">The page with the form. It has the proof that the form is ours.</param>
    /// <returns>Where it leads. Null: it stays on the page.</returns>
    private async Task<string?> PostAsync(HttpClient browser, string place, (string, string)[]? fields = null, string from = "/")
    {
        using var form = Form(await TextAsync(browser, from), fields ?? []);
        using var answer = await browser.PostAsync(new Uri(place, UriKind.Relative), form);
        Assert.True((int)answer.StatusCode < 400, $"{place}: {answer.StatusCode}");
        return answer.Headers.Location is { } location ? new Uri(_place, location).AbsolutePath : null;
    }

    private async Task<string?> PlaceAsync(HttpClient browser, string place)
    {
        using var answer = await browser.GetAsync(new Uri(place, UriKind.Relative));
        return answer.Headers.Location is { } location ? new Uri(_place, location).AbsolutePath : null;
    }

    private static async Task<string> TextAsync(HttpClient browser, string place)
    {
        using var answer = await browser.GetAsync(new Uri(place, UriKind.Relative));
        return await answer.Content.ReadAsStringAsync();
    }

    private static async Task<JsonElement> StatusAsync(HttpClient browser)
    {
        using var status = JsonDocument.Parse(await TextAsync(browser, "/live/status"));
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

    private static FormUrlEncodedContent Form(string page, params (string Name, string Value)[] fields) =>
        new(fields.Append(("__RequestVerificationToken", FieldIn(page, "__RequestVerificationToken"))).Select(field => new KeyValuePair<string, string>(field.Item1, field.Item2)));

    private static string FieldIn(string page, string name) => Regex.Match(page, $"name=\"{name}\"[^>]*value=\"([^\"]*)\"").Groups[1].Value;

    private static string SecretIn(string page) => Secret().Match(page).Groups[1].Value.Replace(" ", "", StringComparison.Ordinal);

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

    [GeneratedRegex("Or type in: <code>([A-Z2-7 ]+)</code>")]
    private static partial Regex Secret();

    [GeneratedRegex("<li>([^<]+)</li>")]
    private static partial Regex ListItem();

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
