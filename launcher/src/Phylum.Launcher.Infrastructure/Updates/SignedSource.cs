using System.Net;
using System.Security.Cryptography;
using System.Text;
using Velopack;
using Velopack.Logging;
using Velopack.Sources;

namespace Phylum.Launcher.Infrastructure.Updates;

/// <summary>A new version is there, but nobody with one of our keys has signed it.</summary>
internal sealed class NotSignedException(string message) : Exception(message);

/// <summary>
/// Lets only updates through that are signed. Velopack compares each download with a checksum, but that one lies beside the files: whoever could
/// change them could change it as well.
/// </summary>
/// <param name="inner">Finds the releases and downloads the files. Nothing that it says is believed.</param>
/// <param name="read">Gives a file of a release by its version and name, or null if there is none.</param>
internal sealed class SignedSource(IUpdateSource inner, IReadOnlyList<ECDsa> keys, SemanticVersion? installed, Func<SemanticVersion, string, Task<byte[]?>> read) : IUpdateSource
{
    private const int MostList = 1024 * 1024;

    /// <summary>From the pages that everybody can open. GitHub's interface for programs answers only so often in an hour.</summary>
    public static SignedSource OfGithub(string repository, HttpClient http, SemanticVersion? installed) => new(new GithubSource(repository, accessToken: null, prerelease: false), UpdateKeys.All, installed, async (version, name) =>
    {
        using var answer = await http.GetAsync(new Uri($"{repository}/releases/download/v{version}/{name}"), HttpCompletionOption.ResponseHeadersRead);
        if (answer.StatusCode == HttpStatusCode.NotFound)
        {
            return null;
        }
        answer.EnsureSuccessStatusCode();
        await answer.Content.LoadIntoBufferAsync(MostList);
        return await answer.Content.ReadAsByteArrayAsync();
    });

    public async Task<VelopackAssetFeed> GetReleaseFeed(IVelopackLogger logger, string? appId, string channel, Guid? stagingId = null, VelopackAsset? latestLocalRelease = null)
    {
        var found = (await inner.GetReleaseFeed(logger, appId, channel, stagingId, latestLocalRelease)).Assets.Where(asset => installed is null || asset.Version > installed).ToList();
        if (found.Count == 0)
        {
            return new VelopackAssetFeed();
        }
        var signed = (await Task.WhenAll(found.Select(asset => asset.Version).Distinct().Select(version => SignedOfAsync(version, channel)))).SelectMany(assets => assets).ToHashSet();
        var good = found.Where(asset => signed.Contains(Identity.Of(asset))).ToArray();
        // One that we do not know the key of may be right all the same: it is signed with a key that came with a version between, and this launcher
        // has skipped that one. So it takes the step between first, and knows more afterwards
        return good.Any(asset => asset.Type == VelopackAssetType.Full) ? new VelopackAssetFeed { Assets = good } : throw new NotSignedException($"Version {found.Max(asset => asset.Version)} is not signed");
    }

    public async Task DownloadReleaseEntry(IVelopackLogger logger, VelopackAsset releaseEntry, string localFile, Action<int> progress, CancellationToken cancelToken = default)
    {
        await inner.DownloadReleaseEntry(logger, releaseEntry, localFile, progress, cancelToken);
        // Velopack looks too, at least today. This one does not depend on it
        await using var stream = File.OpenRead(localFile);
        if (!string.Equals(Convert.ToHexString(await SHA256.HashDataAsync(stream, cancelToken)), releaseEntry.SHA256, StringComparison.OrdinalIgnoreCase))
        {
            await stream.DisposeAsync();
            File.Delete(localFile);
            throw new NotSignedException($"{releaseEntry.FileName} is not the file that was signed");
        }
    }

    /// <returns>None if the list of this version is not signed.</returns>
    private async Task<IEnumerable<Identity>> SignedOfAsync(SemanticVersion version, string channel)
    {
        var name = ListSignature.ListOf(channel);
        var (list, signature) = (await read(version, name), await read(version, name + ListSignature.Ending));
        if (list is null || signature is null || !ListSignature.IsBy(keys, channel, list, signature))
        {
            return [];
        }
        // Without the mark that some programs put in front of a text
        return VelopackAssetFeed.FromJson(Encoding.UTF8.GetString(list).TrimStart('\uFEFF')).Assets.Select(Identity.Of);
    }

    /// <summary>All of a file that decides what is installed.</summary>
    private sealed record Identity(string Package, SemanticVersion Version, VelopackAssetType Type, string File, string Checksum, long Size)
    {
        public static Identity Of(VelopackAsset asset) => new(asset.PackageId, asset.Version, asset.Type, asset.FileName, (asset.SHA256 ?? "").ToUpperInvariant(), asset.Size);
    }
}
