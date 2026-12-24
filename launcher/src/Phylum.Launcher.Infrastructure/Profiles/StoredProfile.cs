using System.Text.Json.Serialization;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Infrastructure.Profiles;

/// <summary>A profile as it stands in a file. Files can be damaged or made by others, so everything is checked again.</summary>
internal sealed record StoredProfile(Guid Id, string? Name, string? Key, string? Save)
{
    public static StoredProfile From(Profile profile) =>
        new(profile.Id.Value, profile.Name.Value, Convert.ToBase64String(profile.Key.ToArray()), profile.Save.Value);

    /// <summary>Null if a part is missing or not allowed.</summary>
    public Profile? ToProfile()
    {
        Span<byte> key = stackalloc byte[ProfileKey.Size];
        return Id != Guid.Empty
            && ProfileName.TryCreate(Name, out var name)
            && SaveKey.TryCreate(Save, out var save)
            && Convert.TryFromBase64String(Key ?? "", key, out var length)
            && length == ProfileKey.Size
                ? new Profile(new ProfileId(Id), name, ProfileKey.From(key), save)
                : null;
    }
}

internal sealed record StoredRoster(int Version, Guid? Current, IReadOnlyList<StoredProfile>? Profiles);

[JsonSourceGenerationOptions(PropertyNamingPolicy = JsonKnownNamingPolicy.CamelCase, WriteIndented = true)]
[JsonSerializable(typeof(StoredRoster))]
[JsonSerializable(typeof(StoredProfile))]
internal sealed partial class ProfileJson : JsonSerializerContext;
