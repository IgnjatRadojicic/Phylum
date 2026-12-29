using System.Net;
using System.Text.Json;
using System.Text.Json.Serialization;
using Microsoft.Extensions.Logging;
using Phylum.Launcher.Application.Friends;
using Phylum.Launcher.Domain.Friends;
using Phylum.Launcher.Domain.Profiles;
using Phylum.Launcher.Infrastructure.Files;

namespace Phylum.Launcher.Infrastructure.Friends;

/// <summary>Keeps them in <c>friends/PROFILE.json</c>.</summary>
internal sealed partial class JsonFriendStore(LauncherFolders folders, ILogger<JsonFriendStore> logger) : IFriendStore
{
    public async Task<IReadOnlyList<FriendEntry>> LoadAsync(ProfileId owner, CancellationToken cancellation)
    {
        if (!File.Exists(PathOf(owner)))
        {
            return [];
        }
        try
        {
            var stored = JsonSerializer.Deserialize(await SafeFile.ReadAsync(PathOf(owner), cancellation), FriendJson.Default.StoredFriendArray) ?? [];
            return [.. stored.Select(Read).OfType<FriendEntry>()];  // One that cannot be used must not cost the others
        }
        catch (JsonException fault)
        {
            LogUnusable(fault);
            return [];
        }
    }

    public Task SaveAsync(ProfileId owner, IReadOnlyList<FriendEntry> friends, CancellationToken cancellation)
    {
        StoredFriend[] stored = [.. friends.Select(friend => new StoredFriend(Convert.ToHexStringLower(friend.Key.Value), friend.Name.Value, friend.Picture?.Number, [.. friend.Places.Select(place => place.ToString())]))];
        return SafeFile.WriteAsync(PathOf(owner), JsonSerializer.SerializeToUtf8Bytes(stored, FriendJson.Default.StoredFriendArray), cancellation);
    }

    private static FriendEntry? Read(StoredFriend? stored)
    {
        try
        {
            return stored?.Key is { } key && KeyFingerprint.TryRead(Convert.FromHexString(key), out var who) && ProfileName.TryCreate(stored.Name, out var name)
                ? new FriendEntry(who, name, ProfilePicture.TryCreate(stored.Picture, out var picture) ? picture : null, Wire.PlacesOf(stored.Places))
                : null;
        }
        catch (FormatException)
        {
            return null;
        }
    }

    private string PathOf(ProfileId owner) => Path.Combine(folders.Data, "friends", $"{owner.Value:N}.json");

    [LoggerMessage(LogLevel.Warning, "The list of friends cannot be read, so it starts empty")]
    private partial void LogUnusable(Exception fault);
}

internal sealed record StoredFriend(string? Key, string? Name, int? Picture, IReadOnlyList<string>? Places);

[JsonSourceGenerationOptions(WriteIndented = true, PropertyNamingPolicy = JsonKnownNamingPolicy.CamelCase)]
[JsonSerializable(typeof(StoredFriend[]))]
internal sealed partial class FriendJson : JsonSerializerContext;
