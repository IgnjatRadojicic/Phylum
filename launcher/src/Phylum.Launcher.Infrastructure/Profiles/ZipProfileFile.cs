using System.IO.Compression;
using System.Text.Json;
using System.Xml.Linq;
using Phylum.Launcher.Application.Common;
using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Infrastructure.Profiles;

/// <summary>
/// A zip file with <c>profile.json</c> and, once the profile was played, <c>progress.xml</c> and two pictures for each hero
/// that was changed, such as <c>heroes/4-large.png</c> and <c>heroes/4-thumb.png</c>. With a password, the whole
/// zip file is inside a <see cref="LockedFile"/>.
/// </summary>
internal sealed class ZipProfileFile : IProfileFile
{
    private const string ProfileEntry = "profile.json", ProgressEntry = "progress.xml";
    private const int MaxLooks = 200;  // The game has 100 heroes
    private const int MaxProfileSize = 16 * 1024, MaxProgressSize = 64 * 1024 * 1024, MaxFileSize = 80 * 1024 * 1024;

    public async Task WriteAsync(Stream target, ExportedProfile profile, string? password, CancellationToken cancellation)
    {
        var stored = StoredProfile.From(new Profile(profile.Id, profile.Name, profile.Key, SaveKey.For(profile.Id), profile.Picture));
        using var content = new MemoryStream();
        await using (var zip = await ZipArchive.CreateAsync(content, ZipArchiveMode.Create, leaveOpen: true, null, cancellation))
        {
            await AddAsync(zip, ProfileEntry, JsonSerializer.SerializeToUtf8Bytes(stored, ProfileJson.Default.StoredProfile), cancellation);
            if (profile.Progress is not null)
            {
                await AddAsync(zip, ProgressEntry, profile.Progress, cancellation);
            }
            foreach (var look in profile.Looks ?? [])
            {
                await AddAsync(zip, PictureEntry(look.Hero, "large"), look.Large, cancellation);
                await AddAsync(zip, PictureEntry(look.Hero, "thumb"), look.Thumb, cancellation);
            }
        }
        var file = string.IsNullOrEmpty(password) ? content.ToArray() : LockedFile.Lock(content.ToArray(), password);
        await target.WriteAsync(file, cancellation);
    }

    public async Task<Result<ExportedProfile, ProfileError>> ReadAsync(Stream source, string? password, CancellationToken cancellation)
    {
        if (await ReadToEndAsync(source, MaxFileSize, cancellation) is not { } file)
        {
            return ProfileError.UnreadableFile;
        }
        if (LockedFile.IsLocked(file))
        {
            if (string.IsNullOrEmpty(password))
            {
                return ProfileError.PasswordNeeded;
            }
            if (LockedFile.Unlock(file, password) is not { } opened)
            {
                return ProfileError.WrongPassword;
            }
            file = opened;
        }
        return await ReadZipAsync(file, cancellation) is { } profile ? profile : ProfileError.UnreadableFile;
    }

    private static async Task<ExportedProfile?> ReadZipAsync(byte[] file, CancellationToken cancellation)
    {
        try
        {
            await using var zip = await ZipArchive.CreateAsync(new MemoryStream(file), ZipArchiveMode.Read, leaveOpen: false, null, cancellation);
            if (await ReadEntryAsync(zip, ProfileEntry, MaxProfileSize, cancellation) is not { } description
                || JsonSerializer.Deserialize(description, ProfileJson.Default.StoredProfile)?.ToProfile() is not { } profile)
            {
                return null;
            }
            var progress = await ReadEntryAsync(zip, ProgressEntry, MaxProgressSize, cancellation);
            if (progress is null)
            {
                return new ExportedProfile(profile.Id, profile.Name, profile.Key, null, profile.Picture);
            }
            return ServerSave.Read(progress) is { } save
                ? new ExportedProfile(profile.Id, profile.Name, profile.Key, progress, profile.Picture, await ReadLooksAsync(zip, save, cancellation))
                : null;
        }
        catch (Exception fault) when (fault is InvalidDataException or JsonException)
        {
            return null;
        }
    }

    /// <summary>Asks for the pictures by names of our own, and only for heroes that are in the save.</summary>
    private static async Task<IReadOnlyList<HeroLook>> ReadLooksAsync(ZipArchive zip, XElement save, CancellationToken cancellation)
    {
        var looks = new List<HeroLook>();
        foreach (var id in ServerSave.ChangedHeroes(save).Select(hero => hero.Id).Distinct().Take(MaxLooks))
        {
            var large = await ReadEntryAsync(zip, PictureEntry(id, "large"), HeroLook.MaxBytes, cancellation);
            var thumb = await ReadEntryAsync(zip, PictureEntry(id, "thumb"), HeroLook.MaxBytes, cancellation);
            if (HeroLook.TryCreate(id, large, thumb, out var look))
            {
                looks.Add(look);
            }
        }
        return looks;
    }

    private static string PictureEntry(uint hero, string size) => FormattableString.Invariant($"heroes/{hero}-{size}.png");

    private static async Task AddAsync(ZipArchive zip, string name, ReadOnlyMemory<byte> content, CancellationToken cancellation)
    {
        await using var entry = await zip.CreateEntry(name).OpenAsync(cancellation);
        await entry.WriteAsync(content, cancellation);
    }

    private static async Task<byte[]?> ReadEntryAsync(ZipArchive zip, string name, int maxSize, CancellationToken cancellation)
    {
        if (zip.GetEntry(name) is not { } entry)
        {
            return null;
        }
        await using var packed = await entry.OpenAsync(cancellation);
        return await ReadToEndAsync(packed, maxSize, cancellation) ?? throw new InvalidDataException($"{name} is larger than {maxSize} bytes.");
    }

    /// <summary>Counts what really comes: a small file can claim one size and unpack to another. Null if it is too much.</summary>
    private static async Task<byte[]?> ReadToEndAsync(Stream source, int maxSize, CancellationToken cancellation)
    {
        using var content = new MemoryStream();
        var part = new byte[81920];
        for (int length; (length = await source.ReadAsync(part, cancellation)) > 0;)
        {
            if (content.Length + length > maxSize)
            {
                return null;
            }
            content.Write(part, 0, length);
        }
        return content.ToArray();
    }
}
