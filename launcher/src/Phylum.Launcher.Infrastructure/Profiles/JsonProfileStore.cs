using System.Text.Json;
using Microsoft.Extensions.Logging;
using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Domain.Profiles;
using Phylum.Launcher.Infrastructure.Files;

namespace Phylum.Launcher.Infrastructure.Profiles;

/// <summary>Keeps the profiles in <c>profiles.json</c>.</summary>
internal sealed partial class JsonProfileStore(LauncherFolders folders, ILogger<JsonProfileStore> logger) : IProfileStore
{
    private const int Version = 1;

    private readonly string _path = Path.Combine(folders.Data, "profiles.json");

    public async Task<ProfileRoster> LoadAsync(CancellationToken cancellation)
    {
        if (!File.Exists(_path))
        {
            return new ProfileRoster();
        }
        var content = await File.ReadAllBytesAsync(_path, cancellation);
        if (Read(content) is { } roster)
        {
            return roster;
        }
        // Set aside rather than overwritten: the saves get new profiles, but the old keys are only in here
        var aside = $"{_path}.damaged-{DateTime.UtcNow:yyyyMMdd-HHmmss}";
        File.Move(_path, aside, overwrite: true);
        LogDamaged(aside);
        return new ProfileRoster();
    }

    public Task SaveAsync(ProfileRoster roster, CancellationToken cancellation)
    {
        var stored = new StoredRoster(Version, roster.Current?.Id.Value, [.. roster.Profiles.Select(StoredProfile.From)]);
        return SafeFile.WriteAsync(_path, JsonSerializer.SerializeToUtf8Bytes(stored, ProfileJson.Default.StoredRoster), cancellation);
    }

    private static ProfileRoster? Read(byte[] content)
    {
        StoredRoster? stored;
        try
        {
            stored = JsonSerializer.Deserialize(content, ProfileJson.Default.StoredRoster);
        }
        catch (JsonException)
        {
            return null;
        }
        if (stored?.Version > Version)
        {
            throw new NotSupportedException($"profiles.json is of version {stored.Version}: a newer launcher wrote it.");
        }
        var profiles = stored?.Profiles?.Select(p => p?.ToProfile()).ToList();
        if (profiles is null || profiles.Contains(null))
        {
            return null;
        }
        try
        {
            return new ProfileRoster(profiles!, stored!.Current is { } id ? new ProfileId(id) : null);
        }
        catch (InvalidOperationException)
        {
            return null;  // Two profiles with the same id, name or save: not written by us
        }
    }

    [LoggerMessage(LogLevel.Error, "The list of profiles was damaged and is now {Path}")]
    private partial void LogDamaged(string path);
}
