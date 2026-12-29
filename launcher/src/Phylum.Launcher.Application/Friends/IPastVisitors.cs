namespace Phylum.Launcher.Application.Friends;

/// <summary>What this computer remembers of those who were here.</summary>
public interface IPastVisitors
{
    /// <summary>Whether this key was here, or only this name. Nothing about friends, who are in a list of their own.</summary>
    Task<VisitorPast> PastOfAsync(Visitor visitor, CancellationToken cancellation);
}
