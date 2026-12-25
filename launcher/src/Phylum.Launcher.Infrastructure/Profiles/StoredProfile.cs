using System.Text.Json.Serialization;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Infrastructure.Profiles;

/// <summary>A profile as it stands in a file. Files can be damaged or made by others, so everything is checked again.</summary>
/// <param name="Picture">Files from before there were pictures have none.</param>
internal sealed record StoredProfile(Guid Id, string? Name, string? Key, string? Save, int? Picture = null)
{
    public static StoredProfile From(Profile profile) =>
        new(profile.Id.Value, profile.Name.Value, Convert.ToBase64String(profile.Key.ToArray()), profile.Save.Value, profile.Picture?.Number);

    /// <summary>Null if a part is missing or not allowed.</summary>
    public Profile? ToProfile()
    {
        Span<byte> bytes = stackalloc byte[512];  // A key has about 140
        ProfilePicture.TryCreate(Picture, out var picture);  // A number we do not know is no reason to lose the profile
        return Id != Guid.Empty
            && ProfileName.TryCreate(Name, out var name)
            && SaveKey.TryCreate(Save, out var save)
            && Convert.TryFromBase64String(Key ?? "", bytes, out var length)
            && ProfileKey.TryRead(bytes[..length], out var key)
                ? new Profile(new ProfileId(Id), name, key, save, picture)
                : null;
    }
}

internal sealed record StoredRoster(int Version, Guid? Current, IReadOnlyList<StoredProfile>? Profiles);

[JsonSourceGenerationOptions(PropertyNamingPolicy = JsonKnownNamingPolicy.CamelCase, WriteIndented = true)]
[JsonSerializable(typeof(StoredRoster))]
[JsonSerializable(typeof(StoredProfile))]
internal sealed partial class ProfileJson : JsonSerializerContext;
