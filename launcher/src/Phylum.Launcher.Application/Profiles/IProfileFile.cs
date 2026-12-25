using Phylum.Launcher.Application.Common;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Application.Profiles;

/// <summary>The file in which a profile moves to another computer.</summary>
public interface IProfileFile
{
    /// <param name="password">Null or empty for a file that anyone can open.</param>
    Task WriteAsync(Stream target, ExportedProfile profile, string? password, CancellationToken cancellation);

    /// <summary>The file may come from anywhere, so nothing in it is trusted.</summary>
    /// <returns>The profile, or one of the last three errors.</returns>
    Task<Result<ExportedProfile, ProfileError>> ReadAsync(Stream source, string? password, CancellationToken cancellation);
}

/// <param name="Progress">Null if the profile had not been played.</param>
public sealed record ExportedProfile(ProfileId Id, ProfileName Name, ProfileKey Key, byte[]? Progress, ProfilePicture? Picture = null);
