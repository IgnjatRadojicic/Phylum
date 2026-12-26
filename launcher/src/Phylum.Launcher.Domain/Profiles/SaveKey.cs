using System.Diagnostics.CodeAnalysis;
using Phylum.Launcher.Domain.Friends;

namespace Phylum.Launcher.Domain.Profiles;

/// <summary>The account name under which the server keeps a profile's progress. It becomes a file name there.</summary>
public sealed record SaveKey
{
    private const int MaxLength = 100;

    private const string OwnEnding = "@phylum.local", FriendEnding = "@friends.local", AccountEnding = "@server.local";

    private SaveKey(string value) => Value = value;

    public string Value { get; }

    public static SaveKey For(ProfileId id) => new(id + OwnEnding);

    /// <summary>For a friend who plays on this computer's server. By their key, so that nobody gets another one's.</summary>
    public static SaveKey ForFriend(KeyFingerprint friend) => new(Convert.ToHexStringLower(friend.Value) + FriendEnding);

    /// <summary>
    /// For a new account on a server that is always on. Not by the key, which can change, and not by a number, which another player would
    /// get again if the list of accounts were lost but the progress not.
    /// </summary>
    public static SaveKey NewAccount() => new(Guid.NewGuid().ToString("N") + AccountEnding);

    /// <summary>A copy of a friend's progress. It is no profile of this computer's.</summary>
    public bool IsFriends => Value.EndsWith(FriendEnding, StringComparison.Ordinal);

    /// <summary>The profile this save was made for, or null for a save from before the launcher.</summary>
    public ProfileId? Owner =>
        Value.EndsWith(OwnEnding, StringComparison.Ordinal) && Guid.TryParseExact(Value[..^OwnEnding.Length], "N", out var id)
            ? new ProfileId(id)
            : null;

    /// <summary>Refuses everything that could lead out of the server's folder.</summary>
    public static bool TryCreate(string? text, [NotNullWhen(true)] out SaveKey? key)
    {
        var isValid = text is { Length: > 0 and <= MaxLength }
            && text.All(c => char.IsAsciiLetterOrDigit(c) || c is '@' or '.' or '-' or '_' or '+')
            && text[0] != '.' && text[^1] != '.';
        key = isValid ? new SaveKey(text!) : null;
        return isValid;
    }

    public override string ToString() => Value;
}
