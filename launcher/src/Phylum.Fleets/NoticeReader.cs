using System.Text;

namespace Phylum.Fleets;

/// <summary>
/// Reads what the game server wants the host to know, one line each. It has a file of its own for that: into the log go names and words that
/// players send, and one of them could look like such a line.
/// </summary>
internal sealed class NoticeReader(string log)
{
    /// <summary>In the folder that the game server works in.</summary>
    public const string FileName = "notices.txt";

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
            (_read, _rest) = (0, "");  // Started anew
        }
        using var stream = new FileStream(log, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete);
        _read = Math.Max(_read, stream.Length - MostAtOnce);
        stream.Seek(_read, SeekOrigin.Begin);
        var bytes = new byte[Math.Min(stream.Length - _read, MostAtOnce)];
        var length = stream.ReadAtLeast(bytes, bytes.Length, throwOnEndOfStream: false);
        _read += length;
        var lines = (_rest + Encoding.Latin1.GetString(bytes, 0, length)).Split('\n');
        _rest = lines[^1].Length <= LongestLine ? lines[^1] : "";  // Not finished yet
        return [.. lines[..^1].Select(line => line[..Math.Min(line.Length, LongestLine)].TrimEnd()).Where(line => line.Length > 0)];
    }
}
