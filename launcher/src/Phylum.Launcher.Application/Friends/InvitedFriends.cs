using Phylum.Launcher.Domain.Friends;
using Phylum.Launcher.Domain.Profiles;
using Phylum.Launcher.Domain.Servers;

namespace Phylum.Launcher.Application.Friends;

/// <summary>"Open to friends": a code lets one friend in once, if the player says yes. From then on their key is enough, until the door closes.</summary>
/// <param name="ask">Whether to let somebody in who has a valid code. Asked once for each, not again when they come back.</param>
public sealed class InvitedFriends(Func<Visitor, CancellationToken, Task<bool>> ask, TimeProvider clock) : IEntry
{
    private readonly Lock _gate = new();
    private readonly List<Invitation> _invitations = [];
    private readonly HashSet<KeyFingerprint> _welcome = [];

    public Task<bool> IsWelcomeAsync(KeyFingerprint key, CancellationToken cancellation)
    {
        lock (_gate)
        {
            return Task.FromResult(_welcome.Contains(key));
        }
    }

    public async Task<Admission> AskAsync(Caller caller, CancellationToken cancellation)
    {
        var key = caller.Who.Key;
        lock (_gate)
        {
            if (_welcome.Contains(key))
            {
                return Welcome(key);
            }
            var now = clock.GetUtcNow();
            _invitations.RemoveAll(one => one.Expires <= now);
            if (_invitations.Find(one => one.HasSecret(caller.Secret.Span)) is not { } invitation)
            {
                return new Admission.Refused(Refusal.OldCode);
            }
            _invitations.Remove(invitation);  // Used from here on, whatever the host says
        }
        if (!await ask(caller.Who, cancellation) || cancellation.IsCancellationRequested)  // They may not have waited
        {
            return new Admission.Refused(Refusal.No);
        }
        lock (_gate)
        {
            _welcome.Add(key);
        }
        return Welcome(key);
    }

    public Task ExpectAsync(Invitation invitation, CancellationToken cancellation)
    {
        lock (_gate)
        {
            _invitations.Add(invitation);
        }
        return Task.CompletedTask;
    }

    public void Forget(KeyFingerprint key)
    {
        lock (_gate)
        {
            _welcome.Remove(key);
        }
    }

    public Task<RecoveryCode?> NewRecoveryCodeAsync(KeyFingerprint key, CancellationToken cancellation) => Task.FromResult<RecoveryCode?>(null);

    public Task ConfirmRecoveryCodeAsync(KeyFingerprint key, CancellationToken cancellation) => Task.CompletedTask;

    private static Admission.Welcome Welcome(KeyFingerprint key) => new(SaveKey.ForFriend(key));
}
