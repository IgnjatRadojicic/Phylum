using System.Security.Cryptography;
using System.Text;
using System.Text.Json;
using Phylum.Launcher.Infrastructure.Updates;
using Phylum.Release;
using Velopack;
using Velopack.Logging;
using Velopack.Sources;

namespace Phylum.Launcher.Infrastructure.Tests.Updates;

/// <summary>What a launcher takes from somebody who has the place that updates come from, but not the key.</summary>
public sealed class SignedUpdateTests : IDisposable
{
    private const string Password = "moss lantern 42";

    private readonly string _folder = Directory.CreateTempSubdirectory("phylum-signed-").FullName;
    private readonly ECDsa _daily = ECDsa.Create(ECCurve.NamedCurves.nistP256), _spare = ECDsa.Create(ECCurve.NamedCurves.nistP256), _theirs = ECDsa.Create(ECCurve.NamedCurves.nistP256);
    private readonly ReleasesOfATest _github = new();

    public void Dispose()
    {
        _daily.Dispose();
        _spare.Dispose();
        _theirs.Dispose();
        Directory.Delete(_folder, recursive: true);
    }

    [Theory]
    [InlineData(true)]
    [InlineData(false)]
    public async Task Both_keys_count(bool isDaily)
    {
        _github.Release("0.2.0", isDaily ? _daily : _spare);

        Assert.Equal(["app-0.2.0-full", "app-0.2.0-delta"], await FoundAsync("0.1.0"));
    }

    [Fact]
    public async Task What_nobody_of_us_signed_is_refused()
    {
        _github.Release("0.2.0", _theirs);
        await Assert.ThrowsAsync<NotSignedException>(() => FoundAsync("0.1.0"));

        _github.Release("0.2.0", null);
        await Assert.ThrowsAsync<NotSignedException>(() => FoundAsync("0.1.0"));

        _github.Release("0.2.0", _daily);
        _github.Files["0.2.0/releases.win.json.sig"] = [];
        await Assert.ThrowsAsync<NotSignedException>(() => FoundAsync("0.1.0"));

        _github.Release("0.2.0", _daily);
        await Assert.ThrowsAsync<NotSignedException>(() => FoundAsync("0.1.0", keys: []));  // Built without a key: rather none than any
    }

    [Fact]
    public async Task A_signed_list_cannot_be_changed_or_used_for_something_else()
    {
        // Another file in it, with the checksum that fits
        _github.Release("0.2.0", _daily);
        _github.Files["0.2.0/releases.win.json"] = ReleasesOfATest.ListOf("0.2.0", "evil");
        await Assert.ThrowsAsync<NotSignedException>(() => FoundAsync("0.1.0"));

        // The right list, but Velopack is told something else
        _github.Release("0.2.0", _daily);
        _github.Told["0.2.0"] = ReleasesOfATest.ListOf("0.2.0", "evil");
        await Assert.ThrowsAsync<NotSignedException>(() => FoundAsync("0.1.0"));

        // The one for the other system
        _github.Release("0.2.0", _daily, "linux");
        _github.Files["0.2.0/releases.win.json"] = _github.Files["0.2.0/releases.linux.json"];
        _github.Files["0.2.0/releases.win.json.sig"] = _github.Files["0.2.0/releases.linux.json.sig"];
        await Assert.ThrowsAsync<NotSignedException>(() => FoundAsync("0.1.0"));

        // An older one of ours under a higher number
        _github.Told.Clear();
        _github.Release("0.2.0", _daily);
        _github.Told["0.9.0"] = ReleasesOfATest.ListOf("0.9.0");
        _github.Files["0.9.0/releases.win.json"] = _github.Files["0.2.0/releases.win.json"];
        _github.Files["0.9.0/releases.win.json.sig"] = _github.Files["0.2.0/releases.win.json.sig"];
        Assert.Equal(["app-0.2.0-full", "app-0.2.0-delta"], await FoundAsync("0.1.0"));  // Only what it really is
        await Assert.ThrowsAsync<NotSignedException>(() => FoundAsync("0.2.0"));
    }

    [Fact]
    public async Task Small_updates_go_over_several_versions_and_an_unsigned_one_between_is_left_out()
    {
        _github.Release("0.2.0", null);
        _github.Release("0.3.0", _daily);
        _github.Release("0.4.0", _spare);

        Assert.Equal(["app-0.3.0-full", "app-0.3.0-delta", "app-0.4.0-full", "app-0.4.0-delta"], await FoundAsync("0.1.0"));
        Assert.Equal(["app-0.4.0-full", "app-0.4.0-delta"], await FoundAsync("0.3.0"));
        Assert.Empty(await FoundAsync("0.4.0"));
        Assert.Empty(await FoundAsync("0.5.0"));  // Never back
    }

    [Fact]
    public async Task Whoever_skipped_the_version_with_a_new_key_goes_over_it()
    {
        using var newDaily = ECDsa.Create(ECCurve.NamedCurves.nistP256);
        _github.Release("0.2.0", _spare);  // Has the new key in it
        _github.Release("0.3.0", newDaily);

        Assert.Equal(["app-0.2.0-full", "app-0.2.0-delta"], await FoundAsync("0.1.0"));
        Assert.Equal(["app-0.3.0-full", "app-0.3.0-delta"], await FoundAsync("0.2.0", [newDaily, _spare]));
    }

    [Fact]
    public async Task A_download_has_to_be_the_file_that_was_signed()
    {
        _github.Release("0.2.0", _daily);
        var source = Source("0.1.0");
        var full = (await source.GetReleaseFeed(NullVelopackLogger.Instance, "app", "win")).Assets[0];
        var place = Path.Combine(_folder, "download");

        await source.DownloadReleaseEntry(NullVelopackLogger.Instance, full, place, _ => { });
        Assert.Equal("app-0.2.0-full", await File.ReadAllTextAsync(place));

        _github.Files["app-0.2.0-full"] = Encoding.UTF8.GetBytes("app-0.2.0-evil");
        await Assert.ThrowsAsync<NotSignedException>(() => source.DownloadReleaseEntry(NullVelopackLogger.Instance, full, place, _ => { }));
        Assert.False(File.Exists(place));
    }

    [Fact]
    public async Task The_release_program_signs_only_what_is_whole_and_what_launchers_will_take()
    {
        var file = Path.Combine(_folder, "keys", "daily.pem");
        using var known = ECDsa.Create();
        known.ImportFromPem(KeyFile.Create(file, Password));
        Assert.Throws<IOException>(() => KeyFile.Create(file, Password));  // Never written over
        Assert.DoesNotContain("BEGIN EC", await File.ReadAllTextAsync(file), StringComparison.Ordinal);
        Assert.ThrowsAny<CryptographicException>(() => KeyFile.Open(file, "another one"));
        using var key = KeyFile.Open(file, Password);

        var (draft, folder) = (new Draft(Path.Combine(_folder, "draft"), SemanticVersion.Parse("0.2.0")), Path.Combine(_folder, "draft"));
        Directory.CreateDirectory(folder);
        await Assert.ThrowsAsync<ReleaseException>(() => draft.CheckAsync(default));
        foreach (var channel in new[] { "win", "linux" })
        {
            await File.WriteAllBytesAsync(Path.Combine(folder, $"releases.{channel}.json"), ReleasesOfATest.ListOf("0.2.0"));
        }
        await Assert.ThrowsAsync<ReleaseException>(() => draft.CheckAsync(default));
        foreach (var name in new[] { "app-0.2.0-full", "app-0.2.0-delta" })
        {
            await File.WriteAllTextAsync(Path.Combine(folder, name), name);
        }
        Assert.Equal(4, (await draft.CheckAsync(default)).Count);
        await Assert.ThrowsAsync<ReleaseException>(() => new Draft(folder, SemanticVersion.Parse("0.3.0")).CheckAsync(default));

        Assert.Throws<ReleaseException>(() => draft.Sign(key, [_daily, _spare]));  // Nobody could update any more
        foreach (var made in draft.Sign(key, [known]))
        {
            _github.Files["0.2.0/" + Path.GetFileName(made)] = await File.ReadAllBytesAsync(made);
        }
        _github.Files["0.2.0/releases.win.json"] = _github.Told["0.2.0"] = await File.ReadAllBytesAsync(Path.Combine(folder, "releases.win.json"));
        Assert.Equal(2, (await FoundAsync("0.1.0", [known])).Count);

        await File.AppendAllTextAsync(Path.Combine(folder, "app-0.2.0-full"), "!");
        await Assert.ThrowsAsync<ReleaseException>(() => draft.CheckAsync(default));
    }

    private SignedSource Source(string installed, IReadOnlyList<ECDsa>? keys = null) => new(_github, keys ?? [_daily, _spare], SemanticVersion.Parse(installed), (version, name) => Task.FromResult(_github.Files.GetValueOrDefault($"{version}/{name}")));

    private async Task<List<string>> FoundAsync(string installed, IReadOnlyList<ECDsa>? keys = null) =>
        [.. (await Source(installed, keys).GetReleaseFeed(NullVelopackLogger.Instance, "app", "win")).Assets.Select(asset => asset.FileName)];

    /// <summary>GitHub, as whoever owns the account can make it look.</summary>
    private sealed class ReleasesOfATest : IUpdateSource
    {
        private static readonly string[] Kinds = ["full", "delta"];

        /// <summary>By version and name, and those to download by their name alone.</summary>
        public Dictionary<string, byte[]> Files { get; } = [];

        /// <summary>The lists as Velopack gets to see them.</summary>
        public SortedDictionary<string, byte[]> Told { get; } = [];

        public void Release(string version, ECDsa? key, string channel = "win")
        {
            var list = ListOf(version);
            (Files[$"{version}/releases.{channel}.json"], Told[version]) = (list, list);
            Files.Remove($"{version}/releases.{channel}.json.sig");
            if (key is not null)
            {
                Files[$"{version}/releases.{channel}.json.sig"] = ListSignature.Sign(key, channel, list);
            }
            foreach (var name in Kinds.Select(kind => $"app-{version}-{kind}"))
            {
                Files[name] = Encoding.UTF8.GetBytes(name);
            }
        }

        public static byte[] ListOf(string version, string content = "") => JsonSerializer.SerializeToUtf8Bytes(new
        {
            Assets = Kinds.Select(kind =>
            {
                var name = $"app-{version}-{kind}";
                var bytes = Encoding.UTF8.GetBytes(name + content);
                return new { PackageId = "app", Version = version, Type = kind == "full" ? "Full" : "Delta", FileName = name, SHA1 = "", SHA256 = Convert.ToHexString(SHA256.HashData(bytes)), Size = bytes.Length };
            }),
        });

        public Task<VelopackAssetFeed> GetReleaseFeed(IVelopackLogger logger, string? appId, string channel, Guid? stagingId = null, VelopackAsset? latestLocalRelease = null) =>
            Task.FromResult(new VelopackAssetFeed { Assets = [.. Told.Values.SelectMany(list => VelopackAssetFeed.FromJson(Encoding.UTF8.GetString(list)).Assets)] });

        public Task DownloadReleaseEntry(IVelopackLogger logger, VelopackAsset releaseEntry, string localFile, Action<int> progress, CancellationToken cancelToken = default) =>
            File.WriteAllBytesAsync(localFile, Files[releaseEntry.FileName], cancelToken);
    }
}
