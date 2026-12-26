using System.Globalization;
using System.Xml.Linq;
using Phylum.Launcher.Infrastructure.Files;
using Phylum.Launcher.Infrastructure.Playing;

namespace Phylum.Launcher.Infrastructure.Tests.Playing;

public sealed class ServerConfigTests : IDisposable
{
    private readonly TemporaryFolders _temporary = new();

    public void Dispose() => _temporary.Dispose();

    [Fact]
    public void Finds_a_program_behind_a_link()
    {
        if (OperatingSystem.IsWindows())
        {
            return;  // Making a link there takes special rights
        }
        var real = Directory.CreateDirectory(Path.Combine(_temporary.Folders.Data, "var", "home", "server")).FullName;
        var link = Path.Combine(_temporary.Folders.Data, "home");
        Directory.CreateSymbolicLink(link, Path.Combine("var", "home"));
        Assert.Equal(RealPath.Of(Path.Combine(real, "recap_server")), RealPath.Of(Path.Combine(link, "server", "recap_server")));
        Assert.NotEqual(RealPath.Of(real), RealPath.Of(Path.Combine(link, "other")));
    }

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
