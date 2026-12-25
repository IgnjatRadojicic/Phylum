using Phylum.Launcher.Domain.Friends;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Application.Friends;

/// <summary>Another player, as their launcher shows them. Only the key is proven; name and picture are what they say.</summary>
public sealed record Visitor(KeyFingerprint Key, ProfileName Name, ProfilePicture? Picture);
