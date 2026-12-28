using System.Net;
using Phylum.Launcher.Domain.Friends;
using Phylum.Launcher.Domain.Profiles;
using Phylum.Launcher.Domain.Servers;

namespace Phylum.Launcher.Application.Friends;

/// <summary>Decides who may come in, and who they are here. The door only carries it out.</summary>
public interface IEntry
{
    /// <summary>
    /// Whether they could come in right now with nothing but their key. Asked before, because strangers get few places at the door, and once
    /// more when they are in: they may have been banned that very moment.
    /// </summary>
    Task<bool> IsWelcomeAsync(KeyFingerprint key, CancellationToken cancellation);

    /// <summary>Asked each time somebody comes. Can take as long as a host needs to click.</summary>
    Task<Admission> AskAsync(Caller caller, CancellationToken cancellation);

    /// <summary>A code was made, and whoever brings it may come in once.</summary>
    Task ExpectAsync(Invitation invitation, CancellationToken cancellation);

    /// <summary>They were sent away.</summary>
    void Forget(KeyFingerprint key);

    /// <summary>
    /// A recovery code for an account that has none. It counts for good once the player has it (<see cref="ConfirmRecoveryCodeAsync"/>).
    /// Null where there are no accounts, and for one that has a code: else whoever steals a key could make the owner's code useless.
    /// </summary>
    Task<RecoveryCode?> NewRecoveryCodeAsync(KeyFingerprint key, CancellationToken cancellation);

    Task ConfirmRecoveryCodeAsync(KeyFingerprint key, CancellationToken cancellation);
}

/// <summary>Somebody at the door.</summary>
/// <param name="Secret">Of the code that they bring. Empty if they have none.</param>
/// <param name="RecoveryHash">Of the recovery code that they have proven to have, if they want their account back (<see cref="RecoveryCode.Hash"/>).</param>
public sealed record Caller(Visitor Who, ReadOnlyMemory<byte> Secret, string? RecoveryHash, IPAddress From);

public abstract record Admission
{
    private Admission()
    {
    }

    /// <param name="Name">What they are called here. Null: as they say, with a number behind it if somebody has that name.</param>
    /// <param name="Account">Under which the game server keeps them. Whoever is in with the same one has to go first.</param>
    /// <param name="StaysHere">Whether their progress belongs to this server. Else it comes with them and goes home again.</param>
    /// <param name="NeedsRecoveryCode">Whether they have none yet.</param>
    /// <param name="MutedUntil">Until when they write nothing in the chat.</param>
    public sealed record Welcome(SaveKey Account, ProfileName? Name = null, bool StaysHere = false, bool NeedsRecoveryCode = false, DateTimeOffset? MutedUntil = null) : Admission;

    /// <param name="Text">What the host has to say about it.</param>
    public sealed record Refused(Refusal Why, string? Text = null, DateTimeOffset? Until = null) : Admission;
}

public enum Refusal
{
    /// <summary>The host said no, or did not answer.</summary>
    No,

    /// <summary>The code has ended, or somebody has used it.</summary>
    OldCode,

    /// <summary>The door says this by itself.</summary>
    Full,

    /// <summary>The server has a whitelist, and they are not on it. The admin sees that they want to join.</summary>
    NotOnList,
    Banned,

    /// <summary>Somebody else has this name here.</summary>
    NameTaken,

    /// <summary>Too many new players came from their address lately.</summary>
    TooManyNew,

    /// <summary>Too many new players came from everywhere.</summary>
    TooManyNewHere,

    /// <summary>No account has this recovery code.</summary>
    WrongRecoveryCode,

    /// <summary>They want an account back with a key that has another one here.</summary>
    HasAccount,
}
