using System.IO.Compression;
using System.Text.Json;
using Phylum.Launcher.Application.Common;
using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Infrastructure.Profiles;

/// <summary>
/// A zip file with <c>profile.json</c> and, once the profile was played, <c>progress.xml</c>. With a password, the whole
/// zip file is inside a <see cref="LockedFile"/>.
/// </summary>
internal sealed class ZipProfileFile : IProfileFile
{
    private const string ProfileEntry = "profile.json", ProgressEntry = "progress.xml";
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
            return progress is null || ServerSave.Read(progress) is not null
                ? new ExportedProfile(profile.Id, profile.Name, profile.Key, progress, profile.Picture)
                : null;
        }
        catch (Exception fault) when (fault is InvalidDataException or JsonException)
        {
            return null;
        }
    }

    private static async Task AddAsync(ZipArchive zip, string name, byte[] content, CancellationToken cancellation)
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
