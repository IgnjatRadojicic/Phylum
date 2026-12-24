namespace AssetData.Parser.Catalog;

public sealed class PvpLevels : AssetCatalog
{
    protected override void Build()
    {
        Struct("PVPLevels", 8,
            Array("levels", DataType.Asset, 0)
        );
    }
}
