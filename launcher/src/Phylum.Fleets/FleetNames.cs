namespace Phylum.Fleets;

/// <summary>
/// The door gives the fleets their names. They cannot know them by themselves: in Docker all are made from the same description. One that comes
/// back after a crash gets the name that is free, which is its own if no other has crashed.
/// </summary>
/// <param name="chosen">By the host. Those after them are called "Fleet 3" and so on, by their number.</param>
internal sealed class FleetNames(IReadOnlyList<string> chosen)
{
    private readonly HashSet<string> _taken = new(StringComparer.OrdinalIgnoreCase);

    /// <returns>And its place in the list.</returns>
    public (string Name, int Place) Take()
    {
        lock (_taken)
        {
            for (var i = 0; ; ++i)
            {
                var name = i < chosen.Count ? chosen[i] : $"Fleet {i + 1}";
                if (_taken.Add(name))
                {
                    return (name, i);
                }
            }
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
