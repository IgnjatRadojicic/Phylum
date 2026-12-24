using System.Text.Json;
using System.Text.Json.Serialization;
using Microsoft.Extensions.Logging;
using Phylum.Launcher.Application.Settings;
using Phylum.Launcher.Infrastructure.Files;

namespace Phylum.Launcher.Infrastructure.Settings;

/// <summary>Keeps the settings in <c>settings.json</c>.</summary>
internal sealed partial class JsonSettingsStore(LauncherFolders folders, ILogger<JsonSettingsStore> logger) : ISettingsStore
{
    private readonly string _path = Path.Combine(folders.Data, "settings.json");

    public async Task<LauncherSettings> LoadAsync(CancellationToken cancellation)
    {
        if (!File.Exists(_path))
        {
            return new LauncherSettings();
        }
        try
        {
            var content = await File.ReadAllBytesAsync(_path, cancellation);
            return JsonSerializer.Deserialize(content, SettingsJson.Default.LauncherSettings) ?? new LauncherSettings();
        }
        catch (JsonException fault)
        {
            LogDamaged(fault);
            return new LauncherSettings();
        }
    }

    public Task SaveAsync(LauncherSettings settings, CancellationToken cancellation) =>
        SafeFile.WriteAsync(_path, JsonSerializer.SerializeToUtf8Bytes(settings, SettingsJson.Default.LauncherSettings), cancellation);

    [LoggerMessage(LogLevel.Warning, "The settings were damaged, so the defaults are used")]
    private partial void LogDamaged(Exception fault);
}

[JsonSourceGenerationOptions(WriteIndented = true, PropertyNamingPolicy = JsonKnownNamingPolicy.CamelCase)]
[JsonSerializable(typeof(LauncherSettings))]
internal sealed partial class SettingsJson : JsonSerializerContext;
