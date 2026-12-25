using Phylum.Launcher.Domain.Servers;

namespace Phylum.Launcher.Desktop.Services;

/// <summary>Makes a server's icon out of any picture.</summary>
internal interface IIconMaker
{
    /// <summary>The middle of the picture, shrunk. Null if it is no picture we can read.</summary>
    ServerIcon? Make(Stream picture);
}
