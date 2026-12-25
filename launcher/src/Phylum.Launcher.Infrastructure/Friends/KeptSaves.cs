using Phylum.Launcher.Domain.Friends;
using Phylum.Launcher.Infrastructure.Files;

namespace Phylum.Launcher.Infrastructure.Friends;

/// <summary>
/// Which progress each friend had when they last told. If they come back with the same, they have not played elsewhere, and
/// the copy here is as new or newer: their connection may have broken before the last news reached them.
/// </summary>
internal sealed class KeptSaves(LauncherFolders folders)
{
    public async Task<bool> IsSameAsync(KeyFingerprint friend, byte[]? hash, CancellationToken cancellation) =>
        File.Exists(PathOf(friend)) && (await File.ReadAllBytesAsync(PathOf(friend), cancellation)).AsSpan().SequenceEqual(hash ?? []);

    public Task SetAsync(KeyFingerprint friend, byte[]? hash, CancellationToken cancellation) => SafeFile.WriteAsync(PathOf(friend), hash ?? [], cancellation);

    private string PathOf(KeyFingerprint friend) => Path.Combine(folders.Data, "friends", Convert.ToHexStringLower(friend.Value) + ".kept");
}
