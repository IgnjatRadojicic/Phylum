namespace Phylum.Launcher.Domain.Servers;

/// <summary>A server in the player's own list.</summary>
/// <param name="Name">The player's name for it. The server tells its own only to those who are in.</param>
public sealed record SavedServer(ServerName Name, ServerAddress Address)
{
    /// <summary>The key that an address may say does not make it another place.</summary>
    public bool IsAt(ServerAddress address) => Address.Host == address.Host && Address.Port == address.Port;
}
