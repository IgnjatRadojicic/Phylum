using System.IO.Compression;
using System.Text.Json;
using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Infrastructure.Profiles;

/// <summary>A zip file with <c>profile.json</c> and, once the profile was played, <c>progress.xml</c>.</summary>
internal sealed class ZipProfileFile : IProfileFile
{
    private const string ProfileEntry = "profile.json", ProgressEntry = "progress.xml";
    private const int MaxProfileSize = 16 * 1024, MaxProgressSize = 64 * 1024 * 1024;

    public async Task WriteAsync(Stream target, ExportedProfile profile, CancellationToken cancellation)
    {
        var stored = StoredProfile.From(new Profile(profile.Id, profile.Name, profile.Key, SaveKey.For(profile.Id)));
        await using var zip = await ZipArchive.CreateAsync(target, ZipArchiveMode.Create, leaveOpen: true, null, cancellation);
        await AddAsync(zip, ProfileEntry, JsonSerializer.SerializeToUtf8Bytes(stored, ProfileJson.Default.StoredProfile), cancellation);
        if (profile.Progress is not null)
        {
            await AddAsync(zip, ProgressEntry, profile.Progress, cancellation);
        }
    }

    public async Task<ExportedProfile?> ReadAsync(Stream source, CancellationToken cancellation)
    {
        try
        {
            await using var zip = await ZipArchive.CreateAsync(source, ZipArchiveMode.Read, leaveOpen: true, null, cancellation);
            if (await ReadEntryAsync(zip, ProfileEntry, MaxProfileSize, cancellation) is not { } description
                || JsonSerializer.Deserialize(description, ProfileJson.Default.StoredProfile)?.ToProfile() is not { } profile)
            {
                return null;
            }
            var progress = await ReadEntryAsync(zip, ProgressEntry, MaxProgressSize, cancellation);
            return progress is null || ServerSave.Read(progress) is not null
                ? new ExportedProfile(profile.Id, profile.Name, profile.Key, progress)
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

    /// <summary>Counts what really comes out: a small file can claim one size and unpack to another.</summary>
    private static async Task<byte[]?> ReadEntryAsync(ZipArchive zip, string name, int maxSize, CancellationToken cancellation)
    {
        if (zip.GetEntry(name) is not { } entry)
        {
            return null;
        }
        await using var packed = await entry.OpenAsync(cancellation);
        using var content = new MemoryStream();
        var part = new byte[81920];
        for (int length; (length = await packed.ReadAsync(part, cancellation)) > 0;)
        {
            if (content.Length + length > maxSize)
            {
                throw new InvalidDataException($"{name} is larger than {maxSize} bytes.");
            }
            content.Write(part, 0, length);
        }
        return content.ToArray();
    }
}
