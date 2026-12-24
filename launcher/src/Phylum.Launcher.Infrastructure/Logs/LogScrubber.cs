using System.Text.RegularExpressions;

namespace Phylum.Launcher.Infrastructure.Logs;

/// <summary>Takes out of a log what says who the player is, because it may be posted in public.</summary>
internal sealed partial class LogScrubber(string home, string user, string computer)
{
    private const int ShortestName = 3;  // A shorter one is part of too many words

    public static LogScrubber ForThisComputer() =>
        new(Environment.GetFolderPath(Environment.SpecialFolder.UserProfile), Environment.UserName, Environment.MachineName);

    public string Clean(string text)
    {
        // The home folder first: it holds the user's name. The game writes paths the Windows way on Linux as well
        text = Replace(text, home, "(home)");
        text = Replace(text, home.Replace('/', '\\'), "(home)");
        text = Replace(text, user, "(user)");
        text = Replace(text, computer, "(computer)");
        text = NameLine().Replace(text, "$1 (removed)");
        return SecretLine().Replace(text, "$1 (removed)");
    }

    private static string Replace(string text, string name, string mark) =>
        name.Length < ShortestName ? text : text.Replace(name, mark, StringComparison.OrdinalIgnoreCase);

    /// <summary>In the game's crash reports.</summary>
    [GeneratedRegex(@"^((?:Computer|User) name:)[^\r\n]*", RegexOptions.Multiline | RegexOptions.IgnoreCase)]
    private static partial Regex NameLine();

    /// <summary>The server hides these itself. This is for the one place that somebody forgets.</summary>
    [GeneratedRegex(@"\b((?:PASS|password|token)\s*[=:])[^\r\n]*", RegexOptions.IgnoreCase)]
    private static partial Regex SecretLine();
}
