namespace AssetData.Parser.Catalog;

public sealed class ChainLevels : AssetCatalog
{
    protected override void Build()
    {
        Struct("ChainLevel", 72,
            Field("Unk3", DataType.Asset, 0x0),
            Field("UnkInt", DataType.Int, 0x4),
            Field("Unk4", DataType.Key, 0x14),
            Field("Unk5", DataType.Key, 0x24),
            Field("Unk6", DataType.Key, 0x34),
            Field("Unk7", DataType.Asset, 0x44)
        );
        Struct("ChainLevels", 12,
            ArrayStruct("UnkChainLevel", "ChainLevel", 0x0),
            Field("Unk1", DataType.Float, 0x8)
        );
    }
}
