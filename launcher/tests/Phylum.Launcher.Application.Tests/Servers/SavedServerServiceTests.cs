using Phylum.Launcher.Application.Servers;
using Phylum.Launcher.Domain.Servers;

namespace Phylum.Launcher.Application.Tests.Servers;

public sealed class SavedServerServiceTests
{
    private readonly MemoryStore _store = new();

    [Theory]
    [InlineData("play.example.com", "The Nexus", "The Nexus", "play.example.com")]
    [InlineData("Play.Example.com:5000", " ", "play.example.com", "play.example.com:5000")]
    [InlineData("a-very-long-name-of-a-server.somewhere.example.com", null, "a-very-long-name-of-a-server.som", "a-very-long-name-of-a-server.somewhere.example.com")]
    public async Task Adds_a_server_and_names_it_after_its_address_if_the_player_does_not(string address, string? name, string named, string at)
    {
        var added = await Service().AddAsync(address, name);

        Assert.Equal((named, at), (added.Value?.Name.Value, added.Value?.Address.ToString()));
        Assert.Equal([added.Value!], await Service().GetAsync());
    }

    [Theory]
    [InlineData("nexus", null, SavedServerError.NoAddress)]
    [InlineData("", "The Nexus", SavedServerError.NoAddress)]
    [InlineData("new.example.com", "A name that is far too long for any server", SavedServerError.InvalidName)]
    [InlineData("PLAY.example.com:42200", "Another name", SavedServerError.IsThere)]
    public async Task Says_what_is_wrong_and_changes_nothing(string address, string? name, SavedServerError error)
    {
        await Service().AddAsync("play.example.com", null);

        Assert.Equal(error, (await Service().AddAsync(address, name)).Error);
        Assert.Single(_store.Servers);
    }

    [Fact]
    public async Task Takes_only_the_right_one_off_the_list()
    {
        var first = (await Service().AddAsync("play.example.com", null)).Value!;
        var second = (await Service().AddAsync("play.example.com:5000", null)).Value!;

        await Service().RemoveAsync(first);

        Assert.Equal([second], _store.Servers);
    }

    private SavedServerService Service() => new(_store);

    private sealed class MemoryStore : ISavedServerStore
    {
        public IReadOnlyList<SavedServer> Servers { get; private set; } = [];

        public Task<IReadOnlyList<SavedServer>> LoadAsync(CancellationToken cancellation) => Task.FromResult(Servers);

        public Task SaveAsync(IReadOnlyList<SavedServer> servers, CancellationToken cancellation)
        {
            Servers = servers;
            return Task.CompletedTask;
        }
    }
}
