using System.Text;

namespace Phylum.Launcher.Infrastructure.Logs;

/// <summary>
/// Reads a log that several programs have written to. The launcher writes UTF-8. On Windows the server and the game put
/// paths in with the older encoding of the computer, and a name that is read wrongly cannot be taken out.
/// </summary>
internal static class LogText
{
    private static readonly UTF8Encoding Strict = new(encoderShouldEmitUTF8Identifier: false, throwOnInvalidBytes: true);

    /// <summary>Windows has one for each language, such as 1250 for Serbian in Latin letters.</summary>
    public static Encoding OfThisComputer { get; } = CodePagesEncodingProvider.Instance.GetEncoding(0) ?? Encoding.Latin1;

    /// <param name="older">For each line that is not UTF-8.</param>
    public static string Read(ReadOnlySpan<byte> content, Encoding older)
    {
        var text = new StringBuilder(content.Length);
        while (!content.IsEmpty)
        {
            var end = content.IndexOf((byte)'\n');
            var line = end < 0 ? content : content[..(end + 1)];
            text.Append(ReadLine(line, older));
            content = content[line.Length..];
        }
        return text.ToString();
    }

    private static string ReadLine(ReadOnlySpan<byte> line, Encoding older)
    {
        try
        {
            return Strict.GetString(line);
        }
        catch (DecoderFallbackException)
        {
            return older.GetString(line);
        }
    }
}
