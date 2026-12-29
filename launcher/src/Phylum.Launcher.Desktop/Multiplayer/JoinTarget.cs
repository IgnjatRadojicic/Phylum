using Phylum.Launcher.Domain.Friends;
using Phylum.Launcher.Domain.Profiles;
using Phylum.Launcher.Domain.Servers;

namespace Phylum.Launcher.Desktop.Multiplayer;

/// <summary>Where the player wants to go.</summary>
/// <param name="Code">A friend's code or a server's address.</param>
/// <param name="Name">What we call it, such as "The server does not answer".</param>
/// <param name="IsServer">One with accounts: heroes and progress are its own, and stay there.</param>
internal sealed record JoinTarget(string Code, string Name, bool IsServer)
{
    /// <summary>What the player wants to be called there. Null: as the profile.</summary>
    public ProfileName? As { get; init; }

    /// <summary>To get a lost account back.</summary>
    public RecoveryCode? Recovery { get; init; }

    /// <summary>The player has asked why the server has another key.</summary>
    public bool TrustsNewKey { get; init; }

    /// <summary>For the player's list of servers. Null for a friend's.</summary>
    public ServerAddress? Address { get; init; }

    /// <summary>Somebody from our list, who needs no code from us.</summary>
    public FriendEntry? Friend { get; init; }

    public static JoinTarget Of(FriendEntry friend) => new("", friend.Name.Value, IsServer: false) { Friend = friend };

    public static JoinTarget Of(SavedServer server) => new(server.Address.ToString(), server.Name.Value, IsServer: true) { Address = server.Address };

    /// <summary>What was typed into the field for a friend's code. An address does as well.</summary>
    public static JoinTarget Of(string code) =>
        ServerAddress.TryRead(code, out var address) ? new(code, address.Host, IsServer: true) { Address = address }
        : Invitation.TryRead(code, out var invitation) && invitation.IsServers ? OfAdmin(code, invitation)
        : new(code, "Your friend's server", IsServer: false);

    /// <summary>Its admin has made the code for us. It is good for one visit, but after that the server knows us, and the address will do.</summary>
    private static JoinTarget OfAdmin(string code, Invitation invitation)
    {
        var place = invitation.Places[0];
        return new(code, place.Address.ToString(), IsServer: true) { Address = ServerAddress.TryCreate(place.Address.ToString(), place.Port, invitation.Host, out var address) ? address : null };
    }
}
