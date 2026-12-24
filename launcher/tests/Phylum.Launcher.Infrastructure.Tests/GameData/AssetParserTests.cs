using System.Globalization;
using AssetData.Parser;
using AssetData.Parser.Model;

namespace Phylum.Launcher.Infrastructure.Tests.GameData;

/// <summary>What we rely on in the parser that we took over, tried on every asset of the real game.</summary>
public sealed class AssetParserTests
{
    /// <summary>Kinds without a name. The old unpacker leaves them out as well.</summary>
    private static readonly string[] Ignored = ["0x67E5DE0D", "0x9F56D9AF", "bin"];

    [GameFact]
    public void Reads_every_asset_to_the_last_byte()
    {
        var unfinished = new List<string>();
        ReadAll((name, _, _, parser) =>
        {
            if (parser.Remaining != 0)
            {
                unfinished.Add(name);
            }
        });
        Assert.Empty(unfinished);
    }

    /// <summary>
    /// The game keeps a hash beside most texts. A field that is read in the wrong order or place gets the text of
    /// another one, and then its hash does not fit.
    /// </summary>
    [GameFact]
    public void Every_text_lands_in_its_own_field()
    {
        var checkedTexts = 0;
        var wrong = new List<string>();
        ReadAll((name, asset, content, parser) =>
        {
            foreach (var (text, hashAt) in TextsWithHash(asset, parser))
            {
                checkedTexts++;
                if (!HashesOf(text.Value).Contains(BitConverter.ToUInt32(content, hashAt)))
                {
                    wrong.Add($"{name}: {text.Name} is '{text.Value}'");
                }
            }
        });
        Assert.Empty(wrong);
        Assert.True(checkedTexts > 80_000, $"Only {checkedTexts} texts were checked.");
    }

    private static void ReadAll(Action<string, AssetValue, byte[], AssetParser> check)
    {
        using var package = new DbpfReader(Path.Combine(GameFactAttribute.Game!, "Data", "AssetData_Binary.package"));
        var parser = new AssetParser();
        foreach (var (name, entry) in package.ListAssets().Zip(package.Entries))
        {
            var kind = name[(name.LastIndexOf('.') + 1)..];
            if (Ignored.Contains(kind, StringComparer.OrdinalIgnoreCase))
            {
                continue;
            }
            var layout = parser.GetFileType(kind);
            Assert.True(layout is not null, $"There is no layout for {name}.");
            var content = package.ReadEntry(entry)!;
            check(name, parser.Parse(content, layout.RootStruct, layout.HeaderSize), content, parser);
        }
    }

    private static IEnumerable<(StringValue Text, int HashAt)> TextsWithHash(AssetValue value, AssetParser parser)
    {
        if (value is StructValue part)
        {
            var fields = parser.Structs[part.TypeName].Fields;
            foreach (var text in part.Children.OfType<StringValue>())
            {
                if (fields.First(field => field.Name == text.Name).Type == DataType.Key)
                {
                    // The hash, a type and a group come before the text's place, but after it in a cKeyAsset
                    yield return (text, text.BinaryOffset + (part.TypeName == "cKeyAsset" ? 4 : -12));
                }
            }
        }
        foreach (var inner in value.Children.SelectMany(child => TextsWithHash(child, parser)))
        {
            yield return inner;
        }
    }

    /// <summary>A text is "group!name.type". The hash is that of the name, with or without the type.</summary>
    private static uint[] HashesOf(string text)
    {
        var name = text[(text.IndexOf('!', StringComparison.Ordinal) + 1)..];
        var dot = name.LastIndexOf('.');
        return [HashOf(name), HashOf(dot > 0 ? name[..dot] : name)];
    }

    private static uint HashOf(string name) =>
        name.StartsWith("0x", StringComparison.OrdinalIgnoreCase)
        && uint.TryParse(name.AsSpan(2), NumberStyles.HexNumber, CultureInfo.InvariantCulture, out var number)
            ? number
            : DbpfReader.FnvHash(name);
}
