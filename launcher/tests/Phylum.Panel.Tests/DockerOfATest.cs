using System.Buffers.Binary;
using System.Collections.Concurrent;
using System.Text;
using System.Text.Json;
using Microsoft.AspNetCore.Builder;
using Microsoft.AspNetCore.Hosting;
using Microsoft.AspNetCore.Http;
using Microsoft.Extensions.Hosting;
using Microsoft.Extensions.Logging;

namespace Phylum.Panel.Tests;

/// <summary>Answers as Docker does, as far as the switch asks. It has our server, and next to it a database that is none of our business.</summary>
internal sealed class DockerOfATest : IAsyncDisposable
{
    private static readonly byte[] Refused = Encoding.UTF8.GetBytes("""{"message":"no"}""");

    private readonly WebApplication _app;

    public DockerOfATest(string place)
    {
        var builder = WebApplication.CreateSlimBuilder();
        builder.Logging.ClearProviders();
        builder.WebHost.ConfigureKestrel(server => server.ListenUnixSocket(place));
        _app = builder.Build();
        _app.MapGet("/v1.44/containers/json", (string filters) => filters.Contains("com.docker.compose.project=ours", StringComparison.Ordinal)
            ? Results.Json(Running.Select(one => new { Id = "id-" + one.Key, Labels = new Dictionary<string, string> { ["com.docker.compose.service"] = one.Key }, State = one.Value ? "running" : "exited" }), JsonSerializerOptions.Default)
            : Results.BadRequest());
        _app.MapGet("/v1.44/containers/{id}/json", (string id) => Results.Json(new { State = new { Running = Running[id[3..]], StartedAt = "2027-01-03T10:00:00.123456789Z" } }, JsonSerializerOptions.Default));
        _app.MapGet("/v1.44/containers/{id}/stats", () => Results.Text("""
            {"cpu_stats":{"cpu_usage":{"total_usage":3000},"system_cpu_usage":20000,"online_cpus":4},"precpu_stats":{"cpu_usage":{"total_usage":1000},"system_cpu_usage":10000},
             "memory_stats":{"usage":300,"limit":1000,"stats":{"inactive_file":100}}}
            """));
        _app.MapGet("/v1.44/containers/{id}/logs", (string id, string since) =>
        {
            Asked.Enqueue($"log {id[3..]} {since}");
            return Results.Bytes([.. Piece(1, "2027-01-03T10:00:01.000000005Z hello\n2027-01-03T10:00:02.999999999Z "), .. Piece(2, "\u001b[31mred\u202E <b>\n")]);
        });
        _app.MapPost("/v1.44/containers/{id}/{act}", async (string id, string act, HttpContext context) =>
        {
            Asked.Enqueue($"{act} {id[3..]}");
            if (IsBroken)
            {
                context.Response.StatusCode = 500;
                await context.Response.Body.WriteAsync(Refused);
                return;
            }
            await Slow;
            context.Response.StatusCode = Running[id[3..]] == (act == "start") ? 304 : 204;
            Running[id[3..]] = act == "start";
        });
        _app.Start();
    }

    public ConcurrentDictionary<string, bool> Running { get; } = new() { ["door"] = true, ["fleet-1"] = true, ["fleet-2"] = true, ["panel"] = true, ["switch"] = true, ["prepare"] = false };

    public ConcurrentQueue<string> Asked { get; } = new();

    public Task Slow { get; set; } = Task.CompletedTask;

    public bool IsBroken { get; set; }

    public async ValueTask DisposeAsync() => await _app.DisposeAsync();

    private static byte[] Piece(byte output, string text)
    {
        var (head, content) = (new byte[8], Encoding.UTF8.GetBytes(text));
        head[0] = output;
        BinaryPrimitives.WriteInt32BigEndian(head.AsSpan(4), content.Length);
        return [.. head, .. content];
    }
}
