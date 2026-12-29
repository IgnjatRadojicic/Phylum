using System.Buffers.Binary;
using System.Globalization;
using System.Net.Sockets;
using System.Text;
using System.Text.Json;

namespace Phylum.Switch;

/// <summary>The few things that we want from Docker, through its socket. Whoever has that socket owns the whole computer, so only this program gets it.</summary>
internal sealed class Docker : IDisposable
{
    /// <summary>What Docker 25 and all later ones understand.</summary>
    private const string Version = "/v1.44";

    /// <summary>One answer with a log in it. The panel asks again for the rest.</summary>
    private const int MostLog = 1024 * 1024;

    private readonly HttpClient _http;

    public Docker(string socket) => _http = new HttpClient(new SocketsHttpHandler
    {
        ConnectCallback = async (_, cancellation) =>
        {
            var line = new Socket(AddressFamily.Unix, SocketType.Stream, ProtocolType.Unspecified);
            try
            {
                await line.ConnectAsync(new UnixDomainSocketEndPoint(socket), cancellation);
                return new NetworkStream(line, ownsSocket: true);
            }
            catch
            {
                line.Dispose();
                throw;
            }
        },
    })
    {
        BaseAddress = new Uri("http://docker"),
        Timeout = TimeSpan.FromMinutes(4),  // Stopping waits until everybody's progress is saved
    };

    public void Dispose() => _http.Dispose();

    /// <summary>The project that a container belongs to, as compose calls it.</summary>
    public async Task<string?> ProjectOfAsync(string container, CancellationToken cancellation)
    {
        using var answer = await GetAsync($"/containers/{Uri.EscapeDataString(container)}/json", cancellation);
        return answer.RootElement.GetProperty("Config").GetProperty("Labels").TryGetProperty("com.docker.compose.project", out var project) ? project.GetString() : null;
    }

    /// <returns>All of the project, running or not, but none that were started by hand for one order.</returns>
    public async Task<IReadOnlyList<Container>> ListAsync(string project, CancellationToken cancellation)
    {
        var filter = JsonSerializer.Serialize(new Dictionary<string, string[]> { ["label"] = [$"com.docker.compose.project={project}", "com.docker.compose.oneoff=False"] });
        using var answer = await GetAsync($"/containers/json?all=1&filters={Uri.EscapeDataString(filter)}", cancellation);
        return [.. answer.RootElement.EnumerateArray().Select(one => new Container(
            one.GetProperty("Id").GetString()!, one.GetProperty("Labels").GetProperty("com.docker.compose.service").GetString()!, one.GetProperty("State").GetString() == "running"))];
    }

    public async Task<DateTimeOffset?> StartedAtAsync(string id, CancellationToken cancellation)
    {
        using var answer = await GetAsync($"/containers/{id}/json", cancellation);
        var state = answer.RootElement.GetProperty("State");
        return state.GetProperty("Running").GetBoolean() ? state.GetProperty("StartedAt").GetDateTimeOffset() : null;
    }

    /// <summary>Takes a second: Docker compares two moments.</summary>
    public async Task<(double Processor, long Memory, long Limit)> UseOfAsync(string id, CancellationToken cancellation)
    {
        using var answer = await GetAsync($"/containers/{id}/stats?stream=false", cancellation);
        var (now, before) = (answer.RootElement.GetProperty("cpu_stats"), answer.RootElement.GetProperty("precpu_stats"));
        var (used, passed) = (Total(now) - Total(before), Passed(now) - Passed(before));
        var count = now.TryGetProperty("online_cpus", out var cpus) ? cpus.GetInt32() : 1;
        var memory = answer.RootElement.GetProperty("memory_stats");
        // As "docker stats" counts it: what the disk's cache takes can be had back at any time
        var cache = memory.TryGetProperty("stats", out var parts) && parts.TryGetProperty("inactive_file", out var file) ? file.GetInt64() : 0;
        return (passed > 0 && used > 0 ? 100.0 * used / passed * count : 0, Math.Max(0, Of(memory, "usage") - cache), Of(memory, "limit"));

        static double Total(JsonElement stats) => stats.TryGetProperty("cpu_usage", out var usage) ? Of(usage, "total_usage") : 0;
        static double Passed(JsonElement stats) => Of(stats, "system_cpu_usage");
        static long Of(JsonElement element, string name) => element.TryGetProperty(name, out var value) ? value.GetInt64() : 0;
    }

    public Task StartAsync(string id, CancellationToken cancellation) => PostAsync($"/containers/{id}/start", cancellation);

    /// <param name="patience">Then it is ended by force.</param>
    public Task StopAsync(string id, TimeSpan patience, CancellationToken cancellation) =>
        PostAsync(string.Create(CultureInfo.InvariantCulture, $"/containers/{id}/stop?t={patience.TotalSeconds:0}"), cancellation);

    /// <param name="since">In Docker's own way: seconds, a point and nine digits. Null: the last lines, whenever they came.</param>
    /// <returns>Each line as Docker gives it, with its time in front.</returns>
    public async Task<IReadOnlyList<string>> LogAsync(string id, string? since, int most, CancellationToken cancellation)
    {
        using var answer = await _http.GetAsync(new Uri(string.Create(CultureInfo.InvariantCulture, $"{Version}/containers/{id}/logs?stdout=1&stderr=1&timestamps=1&tail={most}&since={since ?? "0"}"), UriKind.Relative),
            HttpCompletionOption.ResponseHeadersRead, cancellation);
        answer.EnsureSuccessStatusCode();
        await using var stream = await answer.Content.ReadAsStreamAsync(cancellation);
        using var text = new MemoryStream();
        var head = new byte[8];
        // Each piece has eight bytes in front: which of the two outputs it was, and its length
        while (text.Length < MostLog && await stream.ReadAtLeastAsync(head, head.Length, throwOnEndOfStream: false, cancellation) == head.Length)
        {
            var piece = new byte[Math.Min(BinaryPrimitives.ReadUInt32BigEndian(head.AsSpan(4)), MostLog)];
            await stream.ReadExactlyAsync(piece, cancellation);
            text.Write(piece);
        }
        return Encoding.UTF8.GetString(text.ToArray()).Split('\n', StringSplitOptions.RemoveEmptyEntries);
    }

    private async Task<JsonDocument> GetAsync(string what, CancellationToken cancellation)
    {
        using var answer = await _http.GetAsync(new Uri(Version + what, UriKind.Relative), cancellation);
        answer.EnsureSuccessStatusCode();
        return await JsonDocument.ParseAsync(await answer.Content.ReadAsStreamAsync(cancellation), cancellationToken: cancellation);
    }

    /// <summary>What is already so counts as done.</summary>
    private async Task PostAsync(string what, CancellationToken cancellation)
    {
        using var answer = await _http.PostAsync(new Uri(Version + what, UriKind.Relative), content: null, cancellation);
        if (answer.StatusCode != System.Net.HttpStatusCode.NotModified)
        {
            answer.EnsureSuccessStatusCode();
        }
    }
}

internal sealed record Container(string Id, string Service, bool IsRunning);
