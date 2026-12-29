namespace Phylum.Launcher.Application.Updates;

/// <summary>Newer versions of the launcher. The server and our helper for the game are part of it.</summary>
public interface IUpdater
{
    /// <summary>Not if the launcher was never installed, as when it is started from a build.</summary>
    bool IsPossible { get; }

    /// <summary>Downloads a newer version if there is one. It is put in place at the next start, or by <see cref="Restart"/>.</summary>
    /// <param name="progress">From 0 to 1. Nothing is reported if there is nothing to download.</param>
    /// <returns>The version that is ready, or null if this is the newest one.</returns>
    /// <exception cref="UpdateException">There is no connection, the download is damaged, or it is not ours.</exception>
    Task<string?> DownloadAsync(IProgress<double> progress, CancellationToken cancellation);

    /// <summary>Ends the launcher at once and starts the version that was downloaded.</summary>
    void Restart();
}

public sealed class UpdateException : Exception
{
    public UpdateException()
    {
    }

    public UpdateException(string message)
        : base(message)
    {
    }

    public UpdateException(string message, Exception cause)
        : base(message, cause)
    {
    }

    /// <summary>Something was there to download, but it is not signed by us. Whoever offers that may have broken into the place that updates come from.</summary>
    public bool IsForeign { get; init; }
}
