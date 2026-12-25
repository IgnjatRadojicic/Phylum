using System.Security.Cryptography;
using Phylum.Launcher.Domain.Friends;
using Phylum.Launcher.Domain.Profiles;
using Phylum.Launcher.Infrastructure.Files;

namespace Phylum.Launcher.Infrastructure.Friends;

/// <summary>
/// What a host sent us last, and how our save looked when it was stored. As long as our save still looks so, we have not
/// played since, and can tell the host which version we have.
/// </summary>
internal sealed class LastVisit(LauncherFolders folders)
{
    /// <returns>The hash of what that host sent last. Null if we have played since, or were never there.</returns>
    public async Task<byte[]?> FindAsync(ProfileId me, KeyFingerprint host, byte[]? ours, CancellationToken cancellation)
    {
        const int size = SHA256.HashSizeInBytes;
        return File.Exists(PathOf(me, host)) && await File.ReadAllBytesAsync(PathOf(me, host), cancellation) is { Length: 2 * size } note
            && note.AsSpan(size).SequenceEqual(KnownSaves.HashOf(ours)) ? note[..size] : null;
    }

    public Task RememberAsync(ProfileId me, KeyFingerprint host, byte[] received, byte[] stored, CancellationToken cancellation) =>
        SafeFile.WriteAsync(PathOf(me, host), (byte[])[.. KnownSaves.HashOf(received), .. KnownSaves.HashOf(stored)], cancellation);

    private string PathOf(ProfileId me, KeyFingerprint host) => Path.Combine(folders.Data, "visits", $"{me}-{Convert.ToHexStringLower(host.Value)}.last");
}
