using System.Text.Json;
using System.Text.Json.Serialization;
using Microsoft.Extensions.Logging;
using Phylum.Launcher.Application.Servers;
using Phylum.Launcher.Domain.Servers;
using Phylum.Launcher.Infrastructure.Files;

namespace Phylum.Launcher.Infrastructure.Servers;

/// <summary>Keeps the card in <c>server-card.json</c>, with the icon in it.</summary>
internal sealed partial class JsonServerCardStore(LauncherFolders folders, ILogger<JsonServerCardStore> logger) : IServerCardStore
{
    private readonly string _path = Path.Combine(folders.Data, "server-card.json");

    public async Task<ServerCard?> LoadAsync(CancellationToken cancellation)
    {
        if (!File.Exists(_path))
        {
            return null;
        }
        try
        {
            var stored = JsonSerializer.Deserialize(await File.ReadAllBytesAsync(_path, cancellation), ServerCardJson.Default.StoredServerCard);
            if (ServerName.TryCreate(stored?.Name, out var name) && ServerDescription.TryCreate(stored?.Description, out var description))
            {
                ServerIcon.TryCreate(stored?.Icon, out var icon);
                return new ServerCard(name, description, icon);
            }
            LogUnusable(null);
        }
        catch (JsonException fault)
        {
            LogUnusable(fault);
        }
        return null;
    }

    public Task SaveAsync(ServerCard card, CancellationToken cancellation)
    {
        var stored = new StoredServerCard(card.Name.Value, card.Description.Value, card.Icon?.Content.ToArray());
        return SafeFile.WriteAsync(_path, JsonSerializer.SerializeToUtf8Bytes(stored, ServerCardJson.Default.StoredServerCard), cancellation);
    }

    [LoggerMessage(LogLevel.Warning, "The card of the player's server cannot be used, so it starts empty")]
    private partial void LogUnusable(Exception? fault);
}

internal sealed record StoredServerCard(string? Name, string? Description, byte[]? Icon);

[JsonSourceGenerationOptions(WriteIndented = true, PropertyNamingPolicy = JsonKnownNamingPolicy.CamelCase)]
[JsonSerializable(typeof(StoredServerCard))]
internal sealed partial class ServerCardJson : JsonSerializerContext;
