using System.Globalization;
using System.Xml.Linq;
using Phylum.Launcher.Infrastructure.Playing;

namespace Phylum.Launcher.Infrastructure.Tests.Playing;

public sealed class ServerConfigTests : IDisposable
{
    private readonly TemporaryFolders _temporary = new();

    public void Dispose() => _temporary.Dispose();

    [Fact]
    public void Leaves_the_port_free_that_the_game_wants_for_its_levels()
    {
        Directory.CreateDirectory(_temporary.Folders.Server);
        var path = Path.Combine(_temporary.Folders.Server, "config.xml");
        ServerConfig.Write(path);
        var ports = XElement.Load(path).Elements()
            .Where(entry => entry.Attribute("key")!.Value.EndsWith("_PORT", StringComparison.Ordinal))
            .Select(entry => int.Parse(entry.Attribute("value")!.Value, CultureInfo.InvariantCulture))
            .ToList();
        Assert.Equal(9, ports.Distinct().Count());
        Assert.DoesNotContain(3659, ports);
    }
}
