using AssetData.Parser;

namespace Phylum.Launcher.Infrastructure.Tests.GameData;

/// <summary>What we rely on in the parser that we took over, tried on every asset of the real game.</summary>
public sealed class AssetParserTests
{
    /// <summary>Layouts that are not known in full yet. The list has to get empty before the server can use the result.</summary>
    private static readonly string[] Unfinished =
    [
        "AIDefinition", "ChainLevels", "Condition", "LootSuffix", "NonPlayerClass", "Noun", "PVPLevels", "ServerEventDef", "SpaceshipTuning",
    ];

    /// <summary>Kinds without a name. The old unpacker leaves them out as well.</summary>
    private static readonly string[] Ignored = ["0x67E5DE0D", "0x9F56D9AF", "bin"];

    [GameFact]
    public void Reads_the_assets_to_the_last_byte()
    {
        using var package = new DbpfReader(Path.Combine(GameFactAttribute.Game!, "Data", "AssetData_Binary.package"));
        var parser = new AssetParser();

        var incomplete = package.ListAssets().Zip(package.Entries)
            .Select(asset => (Kind: asset.First[(asset.First.LastIndexOf('.') + 1)..], asset.Second))
            .Where(asset => !Ignored.Contains(asset.Kind, StringComparer.OrdinalIgnoreCase))
            .Where(asset => !IsReadInFull(parser, asset.Kind, package.ReadEntry(asset.Second)!))
            .Select(asset => asset.Kind)
            .Distinct(StringComparer.OrdinalIgnoreCase)
            .Order(StringComparer.OrdinalIgnoreCase);

        Assert.Equal(Unfinished, incomplete, StringComparer.OrdinalIgnoreCase);
    }

    private static bool IsReadInFull(AssetParser parser, string kind, byte[] content)
    {
        if (parser.GetFileType(kind) is not { } layout)
        {
            return false;
        }
        try
        {
            parser.Parse(content, layout.RootStruct, layout.HeaderSize);
            return parser.Remaining == 0;
        }
        catch (InvalidOperationException)
        {
            return false;
        }
    }
}
