using System.Net;
using System.Net.Sockets;
using System.Text.RegularExpressions;
using Phylum.Launcher.Infrastructure.Friends;

namespace Phylum.Launcher.Infrastructure.Logs;

/// <summary>Takes out of a log what says who the player and their friends are, because it may be posted in public.</summary>
internal sealed partial class LogScrubber(string home, string user, string computer)
{
    /// <summary>Of all versions of Darkspore, and no address that a player has.</summary>
    private const string GameVersion = "5.3.0.";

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
        text = Address().Replace(text, found => IsOnTheInternet(found.Value) ? "(address)" : found.Value);
        text = NameLine().Replace(text, "$1 (removed)");
        return SecretLine().Replace(text, "$1 (removed)");
    }

    /// <summary>Those of this computer and of a home stay: millions of homes have the same ones, and they help to find a fault.</summary>
    private static bool IsOnTheInternet(string text) =>
        IPAddress.TryParse(text, out var address) && (address.AddressFamily == AddressFamily.InterNetwork
            ? !UpnpRouter.IsPrivate(address) && !text.StartsWith(GameVersion, StringComparison.Ordinal)
            : !IPAddress.IsLoopback(address) && !address.Equals(IPAddress.IPv6Any) && !address.IsIPv6LinkLocal);

    private static string Replace(string text, string name, string mark) =>
        name.Length < ShortestName ? text : text.Replace(name, mark, StringComparison.OrdinalIgnoreCase);

    [GeneratedRegex(@"(?:(?<![\w.])\d{1,3}(?:\.\d{1,3}){3}|(?<![\w.:])(?:[0-9a-f]{0,4}:){2,7}[0-9a-f]{0,4})(?!\w|\.\d)", RegexOptions.IgnoreCase)]
    private static partial Regex Address();

    /// <summary>In the game's crash reports.</summary>
    [GeneratedRegex(@"^((?:Computer|User) name:)[^\r\n]*", RegexOptions.Multiline | RegexOptions.IgnoreCase)]
    private static partial Regex NameLine();

    /// <summary>The server hides these itself. This is for the one place that somebody forgets.</summary>
    [GeneratedRegex(@"\b((?:PASS|password|token)\s*[=:])[^\r\n]*", RegexOptions.IgnoreCase)]
    private static partial Regex SecretLine();
}
