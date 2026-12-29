using System.Security.Cryptography;
using Phylum.Launcher.Domain.Friends;
using Phylum.Launcher.Infrastructure.Files;

namespace Phylum.Launcher.Infrastructure.Friends;

/// <summary>
/// Which versions of a friend's progress our copy here has grown from: the one they came with, and each that we sent them.
/// If they come back with one of these, ours is as new or newer. With any other they have played elsewhere, and theirs counts.
/// </summary>
internal sealed class KnownSaves(LauncherFolders folders)
{
    /// <summary>Older ones than this are not worth remembering: it is one for each time something changed.</summary>
    private const int Most = 2000;

    /// <summary>Stands for having no progress yet.</summary>
    public static byte[] HashOf(byte[]? save) => SHA256.HashData(save ?? []);

    /// <summary>Whether they were ever here.</summary>
    public bool Knows(KeyFingerprint friend) => File.Exists(PathOf(friend));

    public async Task<bool> ContainsAsync(KeyFingerprint friend, byte[]? hash, CancellationToken cancellation) =>
        hash is { Length: SHA256.HashSizeInBytes } && (await ReadAsync(friend, cancellation)).Any(known => known.AsSpan().SequenceEqual(hash));

    public Task BeginAsync(KeyFingerprint friend, byte[] hash, CancellationToken cancellation) => SafeFile.WriteAsync(PathOf(friend), hash, cancellation);

    public async Task AddAsync(KeyFingerprint friend, byte[] hash, CancellationToken cancellation) =>
        await SafeFile.WriteAsync(PathOf(friend), (await ReadAsync(friend, cancellation)).TakeLast(Most).Append(hash).SelectMany(known => known).ToArray(), cancellation);

    private async Task<byte[][]> ReadAsync(KeyFingerprint friend, CancellationToken cancellation) =>
        File.Exists(PathOf(friend)) ? [.. (await File.ReadAllBytesAsync(PathOf(friend), cancellation)).Chunk(SHA256.HashSizeInBytes)] : [];

    private string PathOf(KeyFingerprint friend) => Path.Combine(folders.Data, "friends", Convert.ToHexStringLower(friend.Value) + ".known");
}
