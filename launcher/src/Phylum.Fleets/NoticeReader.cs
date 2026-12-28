using System.Text;

namespace Phylum.Fleets;

/// <summary>
/// Finds in the game server's log what the host should know: lines that begin with <see cref="Mark"/>. The log itself stays in the fleet, and
/// goes with it.
/// </summary>
internal sealed class NoticeReader(string log)
{
    public const string Mark = "NOTICE ";

    private const int LongestLine = 300, MostAtOnce = 1024 * 1024;

    private long _read;
    private string _rest = "";

    /// <summary>What has come since the last time.</summary>
    public IReadOnlyList<string> Read()
    {
        var file = new FileInfo(log);
        if (!file.Exists)
        {
            return [];
        }
        if (file.Length < _read)
        {
            (_read, _rest) = (0, "");  // Started anew, or cut because it had grown large
        }
        using var stream = new FileStream(log, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete);
        _read = Math.Max(_read, stream.Length - MostAtOnce);
        stream.Seek(_read, SeekOrigin.Begin);
        var bytes = new byte[Math.Min(stream.Length - _read, MostAtOnce)];
        var length = stream.ReadAtLeast(bytes, bytes.Length, throwOnEndOfStream: false);
        _read += length;
        var lines = (_rest + Encoding.Latin1.GetString(bytes, 0, length)).Split('\n');
        _rest = lines[^1].Length <= LongestLine ? lines[^1] : "";  // Not finished yet
        return [.. lines[..^1].Where(line => line.StartsWith(Mark, StringComparison.Ordinal)).Select(line => line[Mark.Length..Math.Min(line.Length, LongestLine)].TrimEnd())];
    }
}
