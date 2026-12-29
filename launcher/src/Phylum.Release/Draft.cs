using System.Security.Cryptography;
using System.Text;
using Phylum.Launcher.Infrastructure.Updates;
using Velopack;

namespace Phylum.Release;

/// <summary>Something about the release is not as it has to be. Nothing was signed or published.</summary>
internal sealed class ReleaseException(string message) : Exception(message);

/// <summary>The files of a release in a folder, as GitHub has them.</summary>
internal sealed class Draft(string folder, SemanticVersion version)
{
    private static readonly string[] Channels = ["linux", "win"];

    private string PlaceOf(string name) => Path.Combine(folder, name);

    /// <summary>Compares the files with the lists, so that nothing is signed that is not there or not of this version.</summary>
    /// <returns>All files that the lists speak of.</returns>
    public async Task<IReadOnlyList<string>> CheckAsync(CancellationToken cancellation)
    {
        var files = new List<string>();
        foreach (var channel in Channels)
        {
            var name = ListSignature.ListOf(channel);
            if (!File.Exists(PlaceOf(name)))
            {
                throw new ReleaseException($"{name} is missing.");
            }
            var assets = VelopackAssetFeed.FromJson((await File.ReadAllTextAsync(PlaceOf(name), Encoding.UTF8, cancellation)).TrimStart('\uFEFF')).Assets;
            if (assets.Count(asset => asset.Type == VelopackAssetType.Full) != 1 || assets.Any(asset => asset.Version != version))
            {
                throw new ReleaseException($"{name} is not the list of {version} alone.");
            }
            foreach (var asset in assets)
            {
                await CompareAsync(asset, cancellation);
                files.Add(PlaceOf(asset.FileName));
            }
        }
        return files;
    }

    /// <returns>The files with the signatures.</returns>
    /// <param name="trusted">The keys that this version's launchers know. A signature by another one would keep everybody from updating.</param>
    public IReadOnlyList<string> Sign(ECDsa key, IReadOnlyList<ECDsa> trusted)
    {
        var made = new List<string>();
        foreach (var channel in Channels)
        {
            var place = PlaceOf(ListSignature.ListOf(channel));
            var list = File.ReadAllBytes(place);
            var signature = ListSignature.Sign(key, channel, list);
            if (!ListSignature.IsBy(trusted, channel, list, signature))
            {
                throw new ReleaseException("No launcher knows this key: its public half is not in Updates/Keys.");
            }
            File.WriteAllBytes(place + ListSignature.Ending, signature);
            made.Add(place + ListSignature.Ending);
        }
        return made;
    }

    private async Task CompareAsync(VelopackAsset asset, CancellationToken cancellation)
    {
        if (Path.GetFileName(asset.FileName) != asset.FileName || !File.Exists(PlaceOf(asset.FileName)))
        {
            throw new ReleaseException($"{asset.FileName} is missing.");
        }
        await using var stream = File.OpenRead(PlaceOf(asset.FileName));
        if (stream.Length != asset.Size || !string.Equals(Convert.ToHexString(await SHA256.HashDataAsync(stream, cancellation)), asset.SHA256, StringComparison.OrdinalIgnoreCase))
        {
            throw new ReleaseException($"{asset.FileName} is not the file that the list speaks of.");
        }
    }
}
