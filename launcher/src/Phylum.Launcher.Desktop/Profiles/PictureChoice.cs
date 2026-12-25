using Avalonia.Media.Imaging;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Desktop.Profiles;

/// <summary>One picture the player can choose.</summary>
internal sealed record PictureChoice(ProfilePicture Picture, Bitmap Image)
{
    /// <summary>For screen readers.</summary>
    public string Name => $"Picture {Picture.Number + 1}";
}
