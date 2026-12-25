namespace Phylum.Launcher.Domain.Servers;

/// <summary>How a server presents itself in the list, before anybody signs in. The host fills it in.</summary>
public sealed record ServerCard(ServerName Name, ServerDescription Description, ServerIcon? Icon);
