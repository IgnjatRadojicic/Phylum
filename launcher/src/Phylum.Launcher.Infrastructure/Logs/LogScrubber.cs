using System.Globalization;
using System.Net;
using System.Net.Sockets;
using System.Text.RegularExpressions;
using Phylum.Launcher.Infrastructure.Friends;

namespace Phylum.Launcher.Infrastructure.Logs;

/// <summary>Takes out of a log what says who the player and their friends are, because it may be posted in public.</summary>
internal sealed partial class LogScrubber(string home, string user, params string[] computer)
{
    /// <summary>Of all versions of Darkspore, and no address that a player has.</summary>
    private const string GameVersion = "5.3.0.";

    private const int ShortestName = 3;  // A shorter one is part of too many words

    // Windows gives a longer name of the computer only up to its 15th letter, and the network the whole one
    public static LogScrubber ForThisComputer() =>
        new(Environment.GetFolderPath(Environment.SpecialFolder.UserProfile), Environment.UserName, Environment.MachineName, Dns.GetHostName());

    public string Clean(string text)
    {
        // The home folder first: it holds the user's name. The game writes paths the Windows way on Linux as well
        text = Replace(text, home, "(home)");
        text = Replace(text, home.Replace('/', '\\'), "(home)");
        text = Replace(text, user, "(user)");
        text = computer.OrderByDescending(name => name.Length).Aggregate(text, (rest, name) => Replace(rest, name, "(computer)"));
        text = Address().Replace(text, found => IsOnTheInternet(found.Value) ? "(address)" : found.Value);
        text = NetworkCard().Replace(text, "(network card)");
        text = AddressAsNumber().Replace(text, found => IsOnTheInternet(FromNumber(found.Groups[2].Value)) ? $"{found.Groups[1].Value}(address)" : found.Value);
        text = NameLine().Replace(text, "$1 (removed)");
        return SecretLine().Replace(text, "$1 (removed)");
    }

    /// <summary>Those of this computer and of a home stay: millions of homes have the same ones, and they help to find a fault.</summary>
    private static bool IsOnTheInternet(string text) =>
        IPAddress.TryParse(text, out var address) && (address.AddressFamily == AddressFamily.InterNetwork
            ? !UpnpRouter.IsPrivate(address) && !text.StartsWith(GameVersion, StringComparison.Ordinal)
            : !IPAddress.IsLoopback(address) && !address.Equals(IPAddress.IPv6Any) && !address.IsIPv6LinkLocal);

    /// <summary>Only as a word of its own: a computer called "ist" must not take the middle out of "ListType".</summary>
    private static string Replace(string text, string name, string mark) => name.Length < ShortestName ? text
        : Regex.Replace(text, $@"(?<![\p{{L}}\p{{N}}]){Regex.Escape(name)}(?![\p{{L}}\p{{N}}])", mark, RegexOptions.IgnoreCase);

    [GeneratedRegex(@"(?:(?<![\w.])\d{1,3}(?:\.\d{1,3}){3}|(?<![\w.:])(?:[0-9a-f]{0,4}:){2,7}[0-9a-f]{0,4})(?!\w|\.\d)", RegexOptions.IgnoreCase)]
    private static partial Regex Address();

    /// <summary>The game tells it to the server at each sign-in. Every one in the world is different.</summary>
    [GeneratedRegex(@"(?<![\w:-])[0-9a-f]{2}(?:[:-][0-9a-f]{2}){5}(?![\w:-])", RegexOptions.IgnoreCase)]
    private static partial Regex NetworkCard();

    /// <summary>The server's log shows what game and server tell each other, with addresses as one number.</summary>
    [GeneratedRegex(@"(""?IP""?\s*[:=]\s*)(\d{1,10})(?!\d)")]
    private static partial Regex AddressAsNumber();

    private static string FromNumber(string text) => uint.TryParse(text, out var number)
        ? string.Create(CultureInfo.InvariantCulture, $"{number >> 24}.{(number >> 16) & 255}.{(number >> 8) & 255}.{number & 255}") : "";

    /// <summary>In the game's crash reports.</summary>
    [GeneratedRegex(@"^((?:Computer|User) name:)[^\r\n]*", RegexOptions.Multiline | RegexOptions.IgnoreCase)]
    private static partial Regex NameLine();

    /// <summary>The server hides these itself. This is for the one place that somebody forgets.</summary>
    [GeneratedRegex(@"\b((?:PASS|password|token)\s*[=:])[^\r\n]*", RegexOptions.IgnoreCase)]
    private static partial Regex SecretLine();
}
