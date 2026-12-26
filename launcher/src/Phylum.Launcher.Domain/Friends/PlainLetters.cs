using System.Numerics;

namespace Phylum.Launcher.Domain.Friends;

/// <summary>Bytes as something that people copy, read out and type.</summary>
internal static class PlainLetters
{
    /// <summary>No capitals, nothing that a chat takes for formatting, and nothing that looks like something else (0 o, 1 l i).</summary>
    private const string Letters = "abcdefghjkmnpqrstuvwxyz23456789";

    // As one large number in base 31, with a leading 1 so that zeros in front are not lost
    public static string Write(ReadOnlySpan<byte> bytes)
    {
        var number = new BigInteger([1, .. bytes], isUnsigned: true, isBigEndian: true);
        var letters = new Stack<char>();
        for (; number > 0; number /= Letters.Length)
        {
            letters.Push(Letters[(int)(number % Letters.Length)]);
        }
        return string.Concat(letters);
    }

    public static byte[]? Read(string letters)
    {
        var number = BigInteger.Zero;
        foreach (var letter in letters)
        {
            var value = Letters.IndexOf(letter, StringComparison.Ordinal);
            if (value < 0)
            {
                return null;
            }
            number = number * Letters.Length + value;
        }
        var bytes = number.ToByteArray(isUnsigned: true, isBigEndian: true);
        return bytes[0] == 1 ? bytes[1..] : null;
    }

    /// <summary>What somebody pasted, without spaces, line ends, or a sentence's full stop around it.</summary>
    public static string Clean(string? text) =>
        string.Concat((text ?? "").Where(c => !char.IsWhiteSpace(c))).ToLowerInvariant().Trim('.', ',', '"', '\'', '`', '<', '>');
}
