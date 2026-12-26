using Velopack;

namespace Phylum.Launcher.Infrastructure.Updates;

/// <summary>An update that an earlier start has downloaded.</summary>
public static class WaitingUpdate
{
    private const string AfterUpdate = "--after-update";

    /// <summary>
    /// Puts it in place and starts the new version. Only for the one Phylum that runs, before it does anything else: the
    /// installer ends every other.
    /// </summary>
    /// <returns>Whether this program is about to end for it.</returns>
    public static bool Install(string[] args)
    {
        var manager = new UpdateManager(VelopackUpdater.Source());
        // One that cannot be put in place would otherwise be tried again and again
        if (args.Contains(AfterUpdate) || !manager.IsInstalled || manager.UpdatePendingRestart is not { } ready)
        {
            return false;
        }
        manager.ApplyUpdatesAndRestart(ready, [AfterUpdate]);
        return true;
    }
}
