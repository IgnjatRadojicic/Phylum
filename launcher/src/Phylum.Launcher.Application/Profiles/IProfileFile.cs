using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Application.Profiles;

/// <summary>The file in which a profile moves to another computer.</summary>
public interface IProfileFile
{
    Task WriteAsync(Stream target, ExportedProfile profile, CancellationToken cancellation);

    /// <summary>Null if this is not such a file. It may come from anywhere, so nothing in it is trusted.</summary>
    Task<ExportedProfile?> ReadAsync(Stream source, CancellationToken cancellation);
}

/// <param name="Progress">Null if the profile had not been played.</param>
public sealed record ExportedProfile(ProfileId Id, ProfileName Name, ProfileKey Key, byte[]? Progress);
