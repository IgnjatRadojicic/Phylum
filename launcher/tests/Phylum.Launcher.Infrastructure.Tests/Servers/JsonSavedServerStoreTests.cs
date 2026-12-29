using System.Security.Cryptography;
using Phylum.Launcher.Application.Servers;
using Phylum.Launcher.Domain.Friends;
using Phylum.Launcher.Domain.Servers;

namespace Phylum.Launcher.Infrastructure.Tests.Servers;

public sealed class JsonSavedServerStoreTests : IDisposable
{
    private readonly TemporaryFolders _temporary = new();

    [Fact]
    public async Task Gives_back_the_servers_in_their_order_with_the_key_that_an_address_says()
    {
        using var pair = ECDsa.Create(ECCurve.NamedCurves.nistP256);
        Assert.True(ServerName.TryCreate("Zelem's Nexus", out var name));
        Assert.True(ServerAddress.TryCreate("play.example.com", 5000, KeyFingerprint.Of(pair.ExportSubjectPublicKeyInfo()), out var known));
        Assert.True(ServerAddress.TryRead("192.0.2.7", out var plain));
        SavedServer[] servers = [new(name, known), new(name, plain)];

        await Store().SaveAsync(servers, CancellationToken.None);

        Assert.Equal(servers, await Store().LoadAsync(CancellationToken.None));
    }

    [Theory]
    [InlineData("not json", 0)]
    [InlineData("null", 0)]
    [InlineData("""[null, { "name": "x", "address": "nexus" }, { "name": "", "address": "a.example.com" }, { "name": "x", "address": "b.example.com" }]""", 1)]
    public async Task Keeps_what_can_be_used(string content, int count)
    {
        Directory.CreateDirectory(_temporary.Folders.Data);
        await File.WriteAllTextAsync(Path.Combine(_temporary.Folders.Data, "servers.json"), content);
        Assert.Equal(count, (await Store().LoadAsync(CancellationToken.None)).Count);
    }

    [Fact]
    public async Task Starts_empty_without_a_file() => Assert.Empty(await Store().LoadAsync(CancellationToken.None));

    public void Dispose() => _temporary.Dispose();

    private ISavedServerStore Store() => _temporary.Get<ISavedServerStore>();
}
