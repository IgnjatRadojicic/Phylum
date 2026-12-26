using Microsoft.Extensions.Logging;
using Phylum.Launcher.Application.Updates;
using Velopack;
using Velopack.Sources;

namespace Phylum.Launcher.Infrastructure.Updates;

/// <summary>Takes updates from the project's releases on GitHub. Velopack checks each download and swaps the files.</summary>
internal sealed partial class VelopackUpdater(ILogger<VelopackUpdater> logger) : IUpdater
{
    private const string Releases = "https://github.com/IgnjatRadojicic/Phylum";

    private readonly UpdateManager _manager = new(Source());
    private VelopackAsset? _ready;

    public bool IsPossible => _manager.IsInstalled;

    public async Task<string?> DownloadAsync(IProgress<double> progress, CancellationToken cancellation)
    {
        try
        {
            if (await _manager.CheckForUpdatesAsync() is { } found)
            {
                await _manager.DownloadUpdatesAsync(found, percent => progress.Report(percent / 100.0), cancellation);
                _ready = found.TargetFullRelease;
            }
            else
            {
                _ready = _manager.UpdatePendingRestart;
            }
            return _ready?.Version.ToString();
        }
        catch (Exception fault) when (fault is not OperationCanceledException || !cancellation.IsCancellationRequested)
        {
            LogFailed(fault);
            throw new UpdateException("The update could not be downloaded.", fault);
        }
    }

    public void Restart() => _manager.ApplyUpdatesAndRestart(_ready ?? throw new InvalidOperationException("No update was downloaded."));

    /// <summary>PHYLUM_UPDATES names a folder to use instead, for trying out an update before it is released.</summary>
    internal static IUpdateSource Source() => Environment.GetEnvironmentVariable("PHYLUM_UPDATES") is { Length: > 0 } folder
        ? new SimpleFileSource(new DirectoryInfo(folder))
        : new GithubSource(Releases, accessToken: null, prerelease: false);

    [LoggerMessage(LogLevel.Warning, "The update could not be downloaded")]
    private partial void LogFailed(Exception fault);
}
