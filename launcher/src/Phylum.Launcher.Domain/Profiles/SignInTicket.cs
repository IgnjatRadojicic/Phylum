using System.Security.Cryptography;

namespace Phylum.Launcher.Domain.Profiles;

/// <summary>Lets the game sign in once, in place of a password. The server learns of it from the launcher only.</summary>
public sealed class SignInTicket
{
    private SignInTicket(string value) => Value = value;

    /// <summary>32 small hex letters, the form that the server expects (docs/signin.md).</summary>
    public string Value { get; }

    /// <summary>It is made when the game asks for it, so it is used within moments.</summary>
    public static TimeSpan Validity { get; } = TimeSpan.FromMinutes(5);

    public static SignInTicket New() => new(RandomNumberGenerator.GetHexString(32, lowercase: true));

    /// <summary>Never the ticket itself, so that it cannot end up in a log.</summary>
    public override string ToString() => "(secret)";
}
