using Phylum.Launcher.Application.Friends;
using Phylum.Launcher.Application.Profiles;

namespace Phylum.Launcher.Infrastructure.Friends;

internal sealed class PastVisitors(LauncherFolders folders, ISaveStore saves) : IPastVisitors
{
    private readonly KnownSaves _known = new(folders);

    public async Task<VisitorPast> PastOfAsync(Visitor visitor, CancellationToken cancellation) =>
        _known.Knows(visitor.Key) ? VisitorPast.WasHere
        : (await saves.ListAsync(cancellation)).Any(save => save.Key.IsFriends && string.Equals(save.PlayerName, visitor.Name.Value, StringComparison.OrdinalIgnoreCase)) ? VisitorPast.OnlyTheName
        : VisitorPast.None;
}
