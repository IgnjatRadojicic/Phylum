using System.Text;

namespace Phylum.Launcher.Application.Playing;

/// <summary>What the host says to everybody.</summary>
public static class Announcement
{
    /// <summary>In bytes, for the game server.</summary>
    public const int Longest = 200;

    /// <returns>In one line, and cut if it is too long. Empty if there is nothing in it.</returns>
    public static string Clean(string text)
    {
        var clean = new StringBuilder();
        var length = 0;
        foreach (var letter in string.Join(' ', text.Split((char[]?)null, StringSplitOptions.RemoveEmptyEntries)).EnumerateRunes())
        {
            if (Rune.IsControl(letter))
            {
                continue;
            }
            if ((length += letter.Utf8SequenceLength) > Longest)
            {
                break;
            }
            clean.Append(letter);
        }
        return clean.ToString();
    }
}
