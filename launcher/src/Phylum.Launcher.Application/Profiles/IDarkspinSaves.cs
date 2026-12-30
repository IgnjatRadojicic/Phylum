using Phylum.Launcher.Application.Common;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Application.Profiles;

/// <summary>The profiles of Darkspin, another server for the game, which keeps them in the game's folder. They are only read.</summary>
public interface IDarkspinSaves
{
    /// <summary>Whether there are any on this computer. Does not open them.</summary>
    Task<bool> AreThereAsync(CancellationToken cancellation);

    /// <returns>Those who are through the tutorial, or one of the errors about Darkspin.</returns>
    Task<Result<DarkspinProfile[], ProfileError>> ReadAsync(CancellationToken cancellation);
}

/// <param name="Name">As Darkspin has it. We may not allow it.</param>
/// <param name="Progress">The same as a save of our server.</param>
/// <param name="Looks">Of the heroes that were changed in the editor.</param>
public sealed record DarkspinProfile(string Name, ProfilePicture? Picture, SaveContents Contents, byte[] Progress, IReadOnlyList<HeroLook> Looks);
