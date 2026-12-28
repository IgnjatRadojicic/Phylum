using System.Globalization;
using System.Text;
using System.Text.RegularExpressions;
using AssetData.Parser;
using Phylum.Launcher.Domain.Games;
using Phylum.Launcher.Infrastructure.GameData;

namespace Phylum.Launcher.Infrastructure.Guide;

/// <summary>The game's English texts. Each one has a number, which counts only within its table, such as "Blitz".</summary>
internal sealed partial class GameTexts
{
    private readonly Dictionary<(uint Table, uint Id), string> _texts = [];

    /// <exception cref="InvalidDataException">The package is damaged.</exception>
    public GameTexts(GameInstallation game)
    {
        using var package = GamePackage.Open(game, Path.Combine("Locale", "en-us", "Text"));
        foreach (var entry in package.Entries)
        {
            using var lines = new StreamReader(new MemoryStream(package.Read(entry)), Encoding.UTF8, detectEncodingFromByteOrderMarks: true);
            while (lines.ReadLine() is { } line)
            {
                if (Line().Match(line) is { Success: true } text)
                {
                    _texts.TryAdd((entry.Key.InstanceId, uint.Parse(text.Groups[1].Value, NumberStyles.HexNumber, CultureInfo.InvariantCulture)), Symbol().Replace(text.Groups[2].Value, "").Trim());
                }
            }
        }
    }

    public string? Find(string table, uint id) => Find(DbpfReader.FnvHash(table), id);

    public string? Find(uint table, uint id) => _texts.GetValueOrDefault((table, id));

    /// <summary>Signs that only the game's own fonts have, such as the one for a hero's genesis.</summary>
    [GeneratedRegex(@"\p{Co}")]
    private static partial Regex Symbol();

    [GeneratedRegex(@"^\s*0x([0-9a-f]{1,8})\s+(\S.*)$", RegexOptions.IgnoreCase)]
    private static partial Regex Line();
}
