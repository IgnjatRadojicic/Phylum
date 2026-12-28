namespace Phylum.Launcher.Infrastructure.Playing;

/// <summary>Where the game server's program runs from.</summary>
public sealed record ProgramPlace
{
    /// <summary>From a copy in the server's folder. The launcher's own folder is not there to stay.</summary>
    public static readonly ProgramPlace Copied = new() { IsCopied = true };

    /// <summary>From where it came. In a container that is read-only, so whoever breaks into the game server cannot put another program in its place.</summary>
    public static readonly ProgramPlace AsItCame = new();

    public bool IsCopied { get; private init; }
}
