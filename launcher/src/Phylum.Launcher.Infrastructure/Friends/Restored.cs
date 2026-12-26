using Phylum.Launcher.Domain.Friends;
using Phylum.Launcher.Domain.Profiles;
using Phylum.Launcher.Infrastructure.Files;

namespace Phylum.Launcher.Infrastructure.Friends;

/// <summary>
/// Remembers that a player went back to an older version of their progress. A host knows that version and would take its own
/// copy for the newer one, so each host has to take ours once after that.
/// </summary>
internal sealed class Restored(LauncherFolders folders)
{
    public Task MarkAsync(SaveKey save, CancellationToken cancellation) => SafeFile.WriteAsync(MarkOf(save), Guid.NewGuid().ToByteArray(), cancellation);

    /// <returns>Whether this host has not taken our progress since.</returns>
    public async Task<bool> IsNewsForAsync(SaveKey save, KeyFingerprint host, CancellationToken cancellation) =>
        await ReadAsync(MarkOf(save), cancellation) is { } mark && !(await ReadAsync(ToldOf(save, host), cancellation) ?? []).AsSpan().SequenceEqual(mark);

    public async Task ToldAsync(SaveKey save, KeyFingerprint host, CancellationToken cancellation)
    {
        if (await ReadAsync(MarkOf(save), cancellation) is { } mark)
        {
            await SafeFile.WriteAsync(ToldOf(save, host), mark, cancellation);
        }
    }

    private static async Task<byte[]?> ReadAsync(string path, CancellationToken cancellation) => File.Exists(path) ? await File.ReadAllBytesAsync(path, cancellation) : null;

    private string MarkOf(SaveKey save) => Path.Combine(folders.Data, "visits", save.Value + ".restored");

    private string ToldOf(SaveKey save, KeyFingerprint host) => Path.Combine(folders.Data, "visits", $"{save.Value}-{Convert.ToHexStringLower(host.Value)}.told");
}
