namespace Phylum.Fleets;

/// <summary>
/// The door gives the fleets their names. They cannot know them by themselves: in Docker all are made from the same description. One that comes
/// back after a crash gets the name that is free, which is its own if no other has crashed.
/// </summary>
/// <param name="most">So many fleets there are. One that was broken into could open more lines to the door and pose as another fleet, to get its players and their saves.</param>
/// <param name="chosen">By the host. Those after them are called "Fleet 3" and so on, by their number.</param>
internal sealed class FleetNames(IReadOnlyList<string> chosen, int most)
{
    private readonly HashSet<string> _taken = new(StringComparer.OrdinalIgnoreCase);

    /// <returns>And its place in the list. Null if all are there already.</returns>
    public (string Name, int Place)? Take()
    {
        lock (_taken)
        {
            for (var i = 0; i < most; ++i)
            {
                var name = i < chosen.Count ? chosen[i] : $"Fleet {i + 1}";
                if (_taken.Add(name))
                {
                    return (name, i);
                }
            }
            return null;
        }
    }

    public void Return(string name)
    {
        lock (_taken)
        {
            _taken.Remove(name);
        }
    }
}
