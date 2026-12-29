using System.Net;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Domain.Friends;

/// <summary>A player who may ask to come in without a code, and whom we can ask. Both have said yes once.</summary>
/// <param name="Key">Who they are. The name is only what they call themselves.</param>
/// <param name="Places">Where they may be reached, the latest first. A home's address can change.</param>
public sealed record FriendEntry(KeyFingerprint Key, ProfileName Name, ProfilePicture? Picture, IReadOnlyList<IPEndPoint> Places)
{
    public const int MostPlaces = 8;

    /// <summary>What we know now, and the places from before behind the new ones.</summary>
    public FriendEntry After(FriendEntry? before) => this with { Places = [.. Places.Concat(before?.Places ?? []).Distinct().Take(MostPlaces)] };

    public bool Equals(FriendEntry? other) => other is not null && Key == other.Key && Name.Value == other.Name.Value && Picture == other.Picture && Places.SequenceEqual(other.Places);

    public override int GetHashCode() => Key.GetHashCode();
}
