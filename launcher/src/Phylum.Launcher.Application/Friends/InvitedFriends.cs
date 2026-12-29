using Phylum.Launcher.Domain.Friends;
using Phylum.Launcher.Domain.Profiles;
using Phylum.Launcher.Domain.Servers;

namespace Phylum.Launcher.Application.Friends;

/// <summary>
/// "Open to friends": one code for all of them, and none for those in the list of friends. The player is asked about each, and from then on
/// their key is enough until the door closes.
/// </summary>
/// <param name="ask">Whether to let somebody in who has the code or is a friend. Asked once for each, not again when they come back.</param>
public sealed class InvitedFriends(Profile host, Func<Visitor, CancellationToken, Task<HostAnswer>> ask, FriendService friends, IPastVisitors past, TimeProvider clock) : IEntry
{
    /// <summary>Questions to the host at a time, and refusals in a row until the code ends: a new key costs a stranger nothing.</summary>
    private const int MostQuestions = 3, MostRefusals = 3;

    private readonly Lock _gate = new();
    private Invitation? _invitation;
    private int _refusals;

    /// <summary>Who was let in, and whether that was as a friend. Then it ends when they are taken off the list.</summary>
    private readonly Dictionary<KeyFingerprint, bool> _welcome = [];

    /// <summary>Whom the host does not want to be asked about again, and whom they are asked about right now.</summary>
    private readonly HashSet<KeyFingerprint> _refused = [], _asking = [];

    public event Action? CodeEnded;

    public bool HasAccounts => false;

    /// <summary>Longer than a door stays open, and it dies with the door.</summary>
    public TimeSpan CodeLasts { get; } = TimeSpan.FromDays(30);

    public bool HasCode
    {
        get
        {
            lock (_gate)
            {
                return _invitation is not null;
            }
        }
    }

    public async Task<bool> IsWelcomeAsync(KeyFingerprint key, CancellationToken cancellation) => IsWelcome(key, await friends.IsFriendAsync(host.Id, key, cancellation));

    public async Task<Admission> AskAsync(Caller caller, CancellationToken cancellation)
    {
        var key = caller.Who.Key;
        var isFriend = await friends.IsFriendAsync(host.Id, key, cancellation);
        if (IsWelcome(key, isFriend))
        {
            return await WelcomeAsync(caller, isFriend, cancellation);
        }
        // Before we look for what we know about them: that reads files, and a stranger without a code must not make us do it
        if (WhyNot(caller, isFriend) is { } no)
        {
            return new Admission.Refused(no);
        }
        var who = caller.Who with { Past = isFriend ? VisitorPast.Friend : await past.PastOfAsync(caller.Who, cancellation) };
        if (TryBeginAsking(caller, who.Past) is { } reason)
        {
            return new Admission.Refused(reason);
        }
        try
        {
            var answer = await ask(who, cancellation);
            if (cancellation.IsCancellationRequested)
            {
                return new Admission.Refused(Refusal.No);  // They did not wait, or the host has said nothing at all
            }
            if (answer == HostAnswer.Refuse)
            {
                if (!isFriend)  // A friend may ask again, and says nothing about the code
                {
                    Refuse(key);
                }
                return new Admission.Refused(Refusal.No);
            }
            // Asked again: the host may have taken them off the list before they said yes, and then they are a guest like any other, until the door closes
            isFriend = answer == HostAnswer.AddFriend || await friends.IsFriendAsync(host.Id, key, cancellation);
            lock (_gate)
            {
                if (_refused.Contains(key))
                {
                    return new Admission.Refused(Refusal.No);  // Sent away in this moment
                }
                (_welcome[key], _refusals) = (isFriend, 0);
            }
            return await WelcomeAsync(caller, isFriend, cancellation);
        }
        finally
        {
            lock (_gate)
            {
                _asking.Remove(key);
            }
        }
    }

    /// <summary>In place of the last one, which stops working.</summary>
    public Task ExpectAsync(Invitation invitation, CancellationToken cancellation)
    {
        lock (_gate)
        {
            (_invitation, _refusals) = (invitation, 0);
            _refused.Clear();  // It may have been a mistake
        }
        return Task.CompletedTask;
    }

    public void Forget(KeyFingerprint key)
    {
        lock (_gate)
        {
            _welcome.Remove(key);
            _refused.Add(key);
        }
    }

    public Task<RecoveryCode?> NewRecoveryCodeAsync(KeyFingerprint key, CancellationToken cancellation) => Task.FromResult<RecoveryCode?>(null);

    public Task ConfirmRecoveryCodeAsync(KeyFingerprint key, CancellationToken cancellation) => Task.CompletedTask;

    private bool IsWelcome(KeyFingerprint key, bool isFriend)
    {
        lock (_gate)
        {
            return _welcome.TryGetValue(key, out var cameAsFriend) && (isFriend || !cameAsFriend);
        }
    }

    private Refusal? WhyNot(Caller caller, bool isFriend)
    {
        lock (_gate)
        {
            var hasCode = _invitation is { } invitation && invitation.Expires > clock.GetUtcNow() && invitation.HasSecret(caller.Secret.Span);
            return !hasCode && !isFriend ? caller.Secret.IsEmpty ? Refusal.NotAFriend : Refusal.OldCode
                : _refused.Contains(caller.Who.Key) ? Refusal.No  // A friend as well, if they were sent away
                : null;
        }
    }

    /// <returns>Why the host is not asked, or null.</returns>
    private Refusal? TryBeginAsking(Caller caller, VisitorPast known)
    {
        lock (_gate)
        {
            if (WhyNot(caller, known == VisitorPast.Friend) is { } no)  // The code may have ended meanwhile
            {
                return no;
            }
            // Strangers must not take up all questions while a friend waits
            if (_asking.Count >= MostQuestions && known is not (VisitorPast.Friend or VisitorPast.WasHere))
            {
                return Refusal.Full;
            }
            return _asking.Add(caller.Who.Key) ? null : Refusal.No;  // They called twice, and the host sees the first
        }
    }

    private void Refuse(KeyFingerprint key)
    {
        lock (_gate)
        {
            _refused.Add(key);
            if (++_refusals < MostRefusals || _invitation is null)
            {
                return;
            }
            _invitation = null;
        }
        CodeEnded?.Invoke();
    }

    private async Task<Admission> WelcomeAsync(Caller caller, bool isFriend, CancellationToken cancellation)
    {
        if (isFriend)
        {
            await friends.RememberAsync(host.Id, new FriendEntry(caller.Who.Key, caller.Who.Name, caller.Who.Picture, caller.Places), cancellation);  // They may have moved
        }
        return new Admission.Welcome(SaveKey.ForFriend(caller.Who.Key), Host: isFriend ? host : null);
    }
}
