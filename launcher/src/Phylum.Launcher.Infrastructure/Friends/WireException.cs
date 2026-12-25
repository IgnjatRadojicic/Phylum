namespace Phylum.Launcher.Infrastructure.Friends;

/// <summary>The other launcher says something that makes no sense. For us that is as good as a broken line.</summary>
internal sealed class WireException(string message, Exception? inner = null) : IOException(message, inner);
