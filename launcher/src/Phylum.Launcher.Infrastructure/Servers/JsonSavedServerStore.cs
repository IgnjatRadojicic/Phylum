using System.Text.Json;
using System.Text.Json.Serialization;
using Microsoft.Extensions.Logging;
using Phylum.Launcher.Application.Servers;
using Phylum.Launcher.Domain.Servers;
using Phylum.Launcher.Infrastructure.Files;

namespace Phylum.Launcher.Infrastructure.Servers;

/// <summary>Keeps the list in <c>servers.json</c>.</summary>
internal sealed partial class JsonSavedServerStore(LauncherFolders folders, ILogger<JsonSavedServerStore> logger) : ISavedServerStore
{
    private readonly string _path = Path.Combine(folders.Data, "servers.json");

    public async Task<IReadOnlyList<SavedServer>> LoadAsync(CancellationToken cancellation)
    {
        if (!File.Exists(_path))
        {
            return [];
        }
        try
        {
            var stored = JsonSerializer.Deserialize(await File.ReadAllBytesAsync(_path, cancellation), SavedServerJson.Default.StoredServerArray) ?? [];
            var servers = new List<SavedServer>();
            foreach (var one in stored)
            {
                // One that cannot be used must not cost the others
                if (ServerName.TryCreate(one?.Name, out var name) && ServerAddress.TryRead(one?.Address, out var address))
                {
                    servers.Add(new SavedServer(name, address));
                }
            }
            return servers;
        }
        catch (JsonException fault)
        {
            LogUnusable(fault);
            return [];
        }
    }

    public Task SaveAsync(IReadOnlyList<SavedServer> servers, CancellationToken cancellation) =>
        SafeFile.WriteAsync(_path, JsonSerializer.SerializeToUtf8Bytes([.. servers.Select(server => new StoredServer(server.Name.Value, server.Address.ToString()))], SavedServerJson.Default.StoredServerArray), cancellation);

    [LoggerMessage(LogLevel.Warning, "The list of servers cannot be read, so it starts empty")]
    private partial void LogUnusable(Exception fault);
}

internal sealed record StoredServer(string? Name, string? Address);

[JsonSourceGenerationOptions(WriteIndented = true, PropertyNamingPolicy = JsonKnownNamingPolicy.CamelCase)]
[JsonSerializable(typeof(StoredServer[]))]
internal sealed partial class SavedServerJson : JsonSerializerContext;
