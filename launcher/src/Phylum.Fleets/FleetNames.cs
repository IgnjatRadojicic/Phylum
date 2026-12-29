namespace Phylum.Fleets;

/// <summary>What players know the fleets by. Each has its own place in the harbour, so one that comes back after a crash is called as before.</summary>
/// <param name="chosen">By the host. Those after them are called "Fleet 3" and so on, by their number.</param>
internal sealed class FleetNames(IReadOnlyList<string> chosen)
{
    /// <summary>So many fleets a server can have. docker/compose.yaml lists as many.</summary>
    public const int Most = 8;

    public string this[int place] => place < chosen.Count ? chosen[place] : $"Fleet {place + 1}";
}
