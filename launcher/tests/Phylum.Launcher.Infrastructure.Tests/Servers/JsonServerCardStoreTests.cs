using Phylum.Launcher.Application.Servers;
using Phylum.Launcher.Domain.Servers;

namespace Phylum.Launcher.Infrastructure.Tests.Servers;

public sealed class JsonServerCardStoreTests : IDisposable
{
    private readonly TemporaryFolders _temporary = new();

    [Fact]
    public async Task Gives_back_the_card_that_was_saved()
    {
        byte[] png = [0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0, 0, 0, 13, 0x49, 0x48, 0x44, 0x52, 0, 0, 0, 64, 0, 0, 0, 64];
        Assert.True(ServerName.TryCreate("Zelem's Nexus", out var name));
        Assert.True(ServerDescription.TryCreate("Old ruins.\nNo rules.", out var description));
        Assert.True(ServerIcon.TryCreate(png, out var icon));

        await Store().SaveAsync(new ServerCard(name, description, icon), CancellationToken.None);
        var card = await Store().LoadAsync(CancellationToken.None);

        Assert.NotNull(card);
        Assert.Equal((name, description), (card.Name, card.Description));
        Assert.Equal(png, card.Icon?.Content.ToArray());
    }

    [Theory]
    [InlineData("not json")]
    [InlineData("null")]
    [InlineData("""{ "name": "", "description": "x" }""")]
    [InlineData("""{ "name": "x", "icon": "not base64!" }""")]
    public async Task Starts_empty_when_the_file_is_unusable(string content)
    {
        Directory.CreateDirectory(_temporary.Folders.Data);
        await File.WriteAllTextAsync(Path.Combine(_temporary.Folders.Data, "server-card.json"), content);
        Assert.Null(await Store().LoadAsync(CancellationToken.None));
    }

    [Fact]
    public async Task Starts_empty_without_a_file() => Assert.Null(await Store().LoadAsync(CancellationToken.None));

    public void Dispose() => _temporary.Dispose();

    private IServerCardStore Store() => _temporary.Get<IServerCardStore>();
}
