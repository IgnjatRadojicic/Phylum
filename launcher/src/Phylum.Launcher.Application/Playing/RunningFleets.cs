namespace Phylum.Launcher.Application.Playing;

/// <summary>One game server with its own players. They meet nobody from the other fleets.</summary>
/// <param name="Id">Never given twice, so that nobody gets into another fleet than the one they chose.</param>
/// <param name="Name">Empty at home, where there is only one.</param>
public sealed record Fleet(int Id, string Name, IServerSession Session);

/// <summary>The game servers that run right now behind one door. At home always one. They come and go while the door is open.</summary>
public sealed class RunningFleets
{
    private readonly Lock _gate = new();
    private readonly List<Fleet> _all = [];
    private int _lastId;

    /// <summary>Always in the same order.</summary>
    public IReadOnlyList<Fleet> Now
    {
        get
        {
            lock (_gate)
            {
                return [.. _all.OrderBy(fleet => fleet.Session.Place).ThenBy(fleet => fleet.Id)];
            }
        }
    }

    public static RunningFleets Of(IServerSession only)
    {
        var fleets = new RunningFleets();
        fleets.Add("", only);
        return fleets;
    }

    public Fleet Add(string name, IServerSession session)
    {
        lock (_gate)
        {
            var fleet = new Fleet(++_lastId, name, session);
            _all.Add(fleet);
            return fleet;
        }
    }

    /// <summary>Nobody gets in there any more.</summary>
    public void Remove(Fleet fleet)
    {
        lock (_gate)
        {
            _all.Remove(fleet);
        }
    }
}
