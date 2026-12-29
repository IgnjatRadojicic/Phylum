using System.Net;
using Phylum.Launcher.Application.Friends;
using Phylum.Launcher.Domain.Friends;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Infrastructure.Tests.Friends;

public sealed class JsonFriendStoreTests : IDisposable
{
    private readonly TemporaryFolders _temporary = new();
    private readonly ProfileId _me = ProfileId.New();

    [Fact]
    public async Task Each_profile_gets_its_own_friends_back()
    {
        FriendEntry[] friends = [Friend("Ana", "192.168.1.7:42200", "[2001:db8::1]:42200"), Friend("Ben") with { Picture = ProfilePicture.All[3] }];

        await Store().SaveAsync(_me, friends, CancellationToken.None);

        Assert.Equal(friends, await Store().LoadAsync(_me, CancellationToken.None));
        Assert.Empty(await Store().LoadAsync(ProfileId.New(), CancellationToken.None));
    }

    [Theory]
    [InlineData("not json", 0)]
    [InlineData("null", 0)]
    [InlineData("""[null, { "key": "zz", "name": "x" }, { "key": "00", "name": "x" }, { "name": "x" }, { "key": "000102030405060708090a0b0c0d0e0f", "name": "" }, { "key": "000102030405060708090a0b0c0d0e0f", "name": "Ana", "picture": 999, "places": ["x"] }]""", 1)]
    public async Task Keeps_what_can_be_used(string content, int count)
    {
        var folder = Path.Combine(_temporary.Folders.Data, "friends");
        Directory.CreateDirectory(folder);
        await File.WriteAllTextAsync(Path.Combine(folder, $"{_me.Value:N}.json"), content);
        Assert.Equal(count, (await Store().LoadAsync(_me, CancellationToken.None)).Count);
    }

    [Fact]
    public async Task The_latest_place_comes_first_and_the_older_ones_stay()
    {
        var service = _temporary.Get<FriendService>();
        var changes = 0;
        service.Changed += () => ++changes;
        var ana = Friend("Ana", "192.168.1.7:42200");

        await service.RememberAsync(_me, ana);
        await service.RememberAsync(_me, ana);  // Nothing new
        await service.RememberAsync(_me, ana with { Places = Friend("Ana", "9.8.7.6:42200").Places });

        Assert.Equal(["9.8.7.6:42200", "192.168.1.7:42200"], Assert.Single(await service.GetAsync(_me)).Places.Select(place => place.ToString()));
        Assert.Equal(2, changes);
        await service.RemoveAsync(_me, ana.Key);
        Assert.False(await service.IsFriendAsync(_me, ana.Key));
    }

    public void Dispose() => _temporary.Dispose();

    private IFriendStore Store() => _temporary.Get<IFriendStore>();

    private static FriendEntry Friend(string name, params string[] places) =>
        new(KeyFingerprint.Of(ProfileKey.New().PublicKey.Span), ProfileName.TryCreate(name, out var valid) ? valid : throw new InvalidOperationException(name), null, [.. places.Select(IPEndPoint.Parse)]);
}
