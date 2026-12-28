namespace Phylum.Launcher.Application.Friends;

/// <summary>A fleet as players see it before they go in.</summary>
/// <param name="Players">Who is there, to find friends by.</param>
public sealed record FleetInfo(int Id, string Name, int Places, IReadOnlyList<string> Players)
{
    public bool IsFull => Players.Count >= Places;
}

/// <summary>A server has more than one fleet, and the player chooses. It changes while they look at it.</summary>
public sealed class FleetMenu
{
    /// <summary>Fleets come and go, too: one that was here may be gone a moment later. Called from any thread.</summary>
    public event Action? Changed;

    public IReadOnlyList<FleetInfo> Fleets { get; private set; } = [];

    /// <summary>The one that we were in last, if it is still there. The place in a level may still be free.</summary>
    public int? Last { get; private set; }

    /// <summary>The one that we chose was full or gone by then. So the player is asked once more.</summary>
    public bool IsAgain { get; private set; }

    /// <summary>For whoever does not ask the player: where they were, else where most are and there is room.</summary>
    /// <returns>Null if there is no room anywhere right now.</returns>
    public int? Usual => (Fleets.FirstOrDefault(fleet => fleet.Id == Last && !fleet.IsFull)
        ?? Fleets.Where(fleet => !fleet.IsFull).OrderByDescending(fleet => fleet.Players.Count).ThenBy(fleet => fleet.Id).FirstOrDefault())?.Id;

    public void Show(IReadOnlyList<FleetInfo> fleets, int? last, bool isAgain)
    {
        (Fleets, Last, IsAgain) = (fleets, last, isAgain);
        Changed?.Invoke();
    }

    /// <summary>Waits until there is room somewhere, and takes that.</summary>
    public static async Task<int> TakeUsualAsync(FleetMenu menu, CancellationToken cancellation)
    {
        var changed = new SemaphoreSlim(0);  // Not disposed of: a last change may still come
        menu.Changed += Tell;
        try
        {
            while (true)
            {
                if (menu.Usual is { } fleet)
                {
                    return fleet;
                }
                await changed.WaitAsync(cancellation);
            }
        }
        finally
        {
            menu.Changed -= Tell;
        }

        void Tell() => changed.Release();
    }
}
