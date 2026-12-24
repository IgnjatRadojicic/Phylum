using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Application.Profiles;

/// <summary>Keeps the profiles between two starts of the launcher.</summary>
public interface IProfileStore
{
    /// <summary>An empty roster if nothing is stored yet.</summary>
    Task<ProfileRoster> LoadAsync(CancellationToken cancellation);

    Task SaveAsync(ProfileRoster roster, CancellationToken cancellation);
}
