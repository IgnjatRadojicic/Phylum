using System.Buffers.Binary;
using System.Text;

namespace Phylum.Launcher.Infrastructure.Guide;

/// <summary>
/// The texts in one of the game's scripts, which are compiled Lua 5.1. In the order in which the script uses them, so what
/// an entry is set to often comes right after the entry's name. Nothing here runs the script.
/// </summary>
internal static class ScriptConstants
{
    private const byte Nil = 0, Truth = 1, Number = 3, Text = 4;

    /// <returns>Empty if this is no such script.</returns>
    public static IReadOnlyList<string> Read(ReadOnlySpan<byte> script)
    {
        var found = new List<string>();
        if (script.Length > 12 && script[..5].SequenceEqual("\eLuaQ"u8))
        {
            script = script[12..];
            try
            {
                ReadFunction(ref script, found);
            }
            catch (ArgumentOutOfRangeException)
            {
                // It ends too early. What was read is still right
            }
        }
        return found;
    }

    private static void ReadFunction(ref ReadOnlySpan<byte> rest, List<string> found)
    {
        ReadText(ref rest);  // The file it was written in
        rest = rest[12..];  // Its lines, and how many values it takes
        SkipNumbers(ref rest);  // The steps
        for (var count = ReadCount(ref rest); count > 0; count--)
        {
            var kind = rest[0];
            rest = rest[1..];
            switch (kind)
            {
                case Nil:
                    break;
                case Truth:
                    rest = rest[1..];
                    break;
                case Number:
                    rest = rest[4..];  // The game's Lua has numbers of 4 bytes, not of 8 as usual
                    break;
                case Text:
                    found.Add(ReadText(ref rest));
                    break;
                default:
                    throw new ArgumentOutOfRangeException(nameof(rest), kind, "No such constant.");
            }
        }
        for (var count = ReadCount(ref rest); count > 0; count--)
        {
            ReadFunction(ref rest, found);
        }
        SkipNumbers(ref rest);  // The rest is for finding faults
        for (var count = ReadCount(ref rest); count > 0; count--)
        {
            ReadText(ref rest);
            rest = rest[8..];
        }
        for (var count = ReadCount(ref rest); count > 0; count--)
        {
            ReadText(ref rest);
        }
    }

    private static void SkipNumbers(ref ReadOnlySpan<byte> rest)
    {
        var count = ReadCount(ref rest);
        rest = rest[(count * 4)..];
    }

    private static int ReadCount(ref ReadOnlySpan<byte> rest)
    {
        var count = BinaryPrimitives.ReadInt32LittleEndian(rest);
        rest = rest[4..];
        return count;
    }

    private static string ReadText(ref ReadOnlySpan<byte> rest)
    {
        var length = ReadCount(ref rest);
        var text = length > 0 ? Encoding.Latin1.GetString(rest[..(length - 1)]) : "";
        rest = rest[length..];
        return text;
    }
}
