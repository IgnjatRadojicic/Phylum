namespace AssetData.Parser.Catalog;

public sealed class cDoorDef : AssetCatalog
{
    protected override void Build()
    {
        Struct("cDoorDef", 24,
            NStruct("graphicsState_open", "cNewGfxState", 0),
            NStruct("graphicsState_opening", "cNewGfxState", 4),
            NStruct("graphicsState_closed", "cNewGfxState", 8),
            NStruct("graphicsState_closing", "cNewGfxState", 12),
            Bool("clickToOpen", 16),
            Bool("clickToClose", 17),
            UInt32("initialState", 20)
        );
    }
}