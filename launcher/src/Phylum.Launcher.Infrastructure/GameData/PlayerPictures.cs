using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Infrastructure.GameData;

/// <summary>Reads the pictures where <see cref="LevelDataWriter"/> puts them. The server takes them from there as well.</summary>
internal sealed class PlayerPictures(LauncherFolders folders) : IPlayerPictures
{
    public static string PathOf(LauncherFolders folders, ProfilePicture picture) =>
        Path.Combine(folders.Server, "data", "www", "static", "avatar_png", $"{picture.Number}.png");

    public async Task<IReadOnlyDictionary<ProfilePicture, byte[]>> ReadAsync(CancellationToken cancellation)
    {
        var pictures = new Dictionary<ProfilePicture, byte[]>();
        foreach (var picture in ProfilePicture.All)
        {
            var path = PathOf(folders, picture);
            if (File.Exists(path))
            {
                pictures.Add(picture, await File.ReadAllBytesAsync(path, cancellation));
            }
        }
        return pictures;
    }
}
