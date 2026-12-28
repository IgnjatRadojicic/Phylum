using Phylum.Launcher.Application.Playing;
using System.Net;
using System.Net.Sockets;
using System.Xml.Linq;
using Phylum.Launcher.Infrastructure.Playing;

namespace Phylum.Launcher.Infrastructure.Tests.Playing;

public sealed class ServerFilesTests : IDisposable
{
    private readonly TemporaryFolders _temporary = new();
    private readonly string _config;

    public ServerFilesTests()
    {
        Directory.CreateDirectory(_temporary.Folders.Server);
        _config = Path.Combine(_temporary.Folders.Server, "config.xml");
    }

    public void Dispose() => _temporary.Dispose();

    [Fact]
    public void The_server_is_only_for_this_computer_and_has_a_port_for_everything()
    {
        var ports = ServerConfig.Write(_config, ServerSize.Home, ServerRules.Home);
        var values = Read();

        Assert.Equal("127.0.0.1", values["SERVER_HOST"]);
        Assert.Equal((ports.Web, ports.Redirector), (int.Parse(values["SERVER_HTTP_PORT"]), int.Parse(values["SERVER_REDIRECTOR_PORT"])));
        var numbers = values.Where(v => v.Key.EndsWith("_PORT", StringComparison.Ordinal)).Select(v => v.Value).ToArray();
        Assert.Equal(9, numbers.Length);
        Assert.Equal(9, numbers.Distinct().Count());
    }

    [Fact]
    public void Takes_another_port_when_one_is_in_use()
    {
        var usual = ServerConfig.Write(_config, ServerSize.Home, ServerRules.Home);
        using var other = new TcpListener(IPAddress.Loopback, usual.Web);
        other.Start();
        Assert.NotEqual(usual.Web, ServerConfig.Write(_config, ServerSize.Home, ServerRules.Home).Web);
    }

    [Fact]
    public void Copies_only_what_changed_and_leaves_the_rest()
    {
        var (source, target) = (_temporary.Folders.Programs, Path.Combine(_temporary.Folders.Server, "data"));
        Directory.CreateDirectory(Path.Combine(source, "www"));
        File.WriteAllText(Path.Combine(source, "heroes.json"), "old");
        File.WriteAllText(Path.Combine(source, "www", "page.html"), "page");
        FolderCopy.Update(source, target);
        File.WriteAllText(Path.Combine(target, "ours.txt"), "unpacked");
        var page = File.GetCreationTimeUtc(Path.Combine(target, "www", "page.html"));

        File.WriteAllText(Path.Combine(source, "heroes.json"), "new and longer");
        FolderCopy.Update(source, target);

        Assert.Equal("new and longer", File.ReadAllText(Path.Combine(target, "heroes.json")));
        Assert.Equal("page", File.ReadAllText(Path.Combine(target, "www", "page.html")));
        Assert.Equal(page, File.GetCreationTimeUtc(Path.Combine(target, "www", "page.html")));
        Assert.Equal("unpacked", File.ReadAllText(Path.Combine(target, "ours.txt")));
    }

    private Dictionary<string, string> Read() => XElement.Load(_config).Elements("config")
        .ToDictionary(e => e.Attribute("key")!.Value, e => e.Attribute("value")!.Value);
}
