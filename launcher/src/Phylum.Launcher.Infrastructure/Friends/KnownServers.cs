using System.Security.Cryptography;
using System.Text;
using Phylum.Launcher.Domain.Friends;
using Phylum.Launcher.Domain.Servers;
using Phylum.Launcher.Infrastructure.Files;

namespace Phylum.Launcher.Infrastructure.Friends;

/// <summary>
/// Which key a server had when we were first let in there. Its name alone proves nothing: whoever is between us and the server, or has taken
/// over the name, could answer in its place. After the first visit we notice.
/// </summary>
internal sealed class KnownServers(LauncherFolders folders)
{
    /// <returns>Null if we were never there.</returns>
    public async Task<KeyFingerprint?> FindAsync(ServerAddress server, CancellationToken cancellation) =>
        File.Exists(PathOf(server)) && KeyFingerprint.TryRead(await File.ReadAllBytesAsync(PathOf(server), cancellation), out var key) ? key : null;

    public Task RememberAsync(ServerAddress server, KeyFingerprint key, CancellationToken cancellation) => SafeFile.WriteAsync(PathOf(server), key.Value.ToArray(), cancellation);

    /// <summary>Not the name itself: it may hold characters that a file name must not, such as the colons of IPv6.</summary>
    private string PathOf(ServerAddress server) =>
        Path.Combine(folders.Data, "known-servers", Convert.ToHexStringLower(SHA256.HashData(Encoding.UTF8.GetBytes($"{server.Host} {server.Port}")).AsSpan(..16)) + ".key");
}
