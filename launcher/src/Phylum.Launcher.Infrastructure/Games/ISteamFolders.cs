namespace Phylum.Launcher.Infrastructure.Games;

/// <summary>Where Steam may be on this kind of computer. Each platform has its own.</summary>
public interface ISteamFolders
{
    /// <summary>Folders to look for Steam in, the likeliest first. They need not exist.</summary>
    IEnumerable<string> List();
}
