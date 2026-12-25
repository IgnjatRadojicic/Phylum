using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Application.Profiles;

/// <summary>The players' pictures, which the setup took out of the installed game. They are EA's, so Phylum brings none.</summary>
public interface IPlayerPictures
{
    /// <summary>PNG files of 64 x 64. Pictures that are not there are left out, so before the setup it is empty.</summary>
    Task<IReadOnlyDictionary<ProfilePicture, byte[]>> ReadAsync(CancellationToken cancellation);
}
