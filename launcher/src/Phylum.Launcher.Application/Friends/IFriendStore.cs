using Phylum.Launcher.Domain.Friends;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Application.Friends;

/// <summary>Keeps the friends of each profile: they know the profile by its key, not the computer.</summary>
public interface IFriendStore
{
    /// <summary>Empty if there are none yet.</summary>
    Task<IReadOnlyList<FriendEntry>> LoadAsync(ProfileId owner, CancellationToken cancellation);

    Task SaveAsync(ProfileId owner, IReadOnlyList<FriendEntry> friends, CancellationToken cancellation);
}
