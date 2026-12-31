using Phylum.Launcher.Domain.Friends;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Application.Friends;

/// <summary>Another player, as their launcher shows them. Only the key is proven; the rest is what they say.</summary>
/// <param name="ShowsNewItems">Whether their game can show the server's new items.</param>
public sealed record Visitor(KeyFingerprint Key, ProfileName Name, ProfilePicture? Picture, bool ShowsNewItems = false)
{
    /// <summary>What the host's computer knows about them when they ask to come in.</summary>
    public VisitorPast Past { get; init; }
}

public enum VisitorPast
{
    /// <summary>Neither their key nor their name was here.</summary>
    None,

    /// <summary>The host has let this key in before.</summary>
    WasHere,

    /// <summary>Another key had this name. A friend with a new computer, or somebody who poses as them.</summary>
    OnlyTheName,

    /// <summary>In the list of friends.</summary>
    Friend,
}

public enum HostAnswer
{
    Refuse,

    /// <summary>For as long as the server is open.</summary>
    LetIn,

    /// <summary>From now on they can ask without a code.</summary>
    AddFriend,
}
