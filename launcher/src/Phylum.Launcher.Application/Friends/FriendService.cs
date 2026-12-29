using Phylum.Launcher.Domain.Friends;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Application.Friends;

/// <summary>The lists of friends. The page and several connections use them at the same time.</summary>
public sealed class FriendService(IFriendStore store) : IDisposable
{
    private readonly SemaphoreSlim _oneAtATime = new(1);

    /// <summary>Called from any thread.</summary>
    public event Action? Changed;

    public Task<IReadOnlyList<FriendEntry>> GetAsync(ProfileId me, CancellationToken cancellation = default) => store.LoadAsync(me, cancellation);

    public async Task<bool> IsFriendAsync(ProfileId me, KeyFingerprint who, CancellationToken cancellation = default) =>
        (await store.LoadAsync(me, cancellation)).Any(friend => friend.Key == who);

    /// <summary>Adds them, or writes down what is new about them.</summary>
    public Task RememberAsync(ProfileId me, FriendEntry friend, CancellationToken cancellation = default) => ChangeAsync(me, friends =>
    {
        var known = friends.FindIndex(other => other.Key == friend.Key);
        if (known < 0)
        {
            friends.Add(friend.After(null));
        }
        else
        {
            friends[known] = friend.After(friends[known]);
        }
    }, cancellation);

    /// <summary>They notice the next time that they want to come.</summary>
    public Task RemoveAsync(ProfileId me, KeyFingerprint who, CancellationToken cancellation = default) =>
        ChangeAsync(me, friends => friends.RemoveAll(friend => friend.Key == who), cancellation);

    public void Dispose() => _oneAtATime.Dispose();

    private async Task ChangeAsync(ProfileId me, Action<List<FriendEntry>> change, CancellationToken cancellation)
    {
        await _oneAtATime.WaitAsync(cancellation);
        try
        {
            var before = await store.LoadAsync(me, cancellation);
            var after = before.ToList();
            change(after);
            if (after.SequenceEqual(before))
            {
                return;
            }
            await store.SaveAsync(me, after, cancellation);
        }
        finally
        {
            _oneAtATime.Release();
        }
        Changed?.Invoke();
    }
}
