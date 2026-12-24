namespace Phylum.Launcher.Infrastructure.GameData;

/// <summary>
/// What the server expects to be written differently than the parser has it, which uses the game's own names. Only what
/// the server reads is here.
/// </summary>
internal static class ServerNames
{
    private static readonly Dictionary<(string Type, string Field), string> Different = new()
    {
        [("AIDefinition", "ainode")] = "cAINode",
        [("ChainLevels", "UnkChainLevel")] = "ChainLevel",
        [("ChainLevels", "Unk1")] = "unkFloat",
        [("ChainLevel", "Unk3")] = "unk1",
        [("ChainLevel", "UnkInt")] = "unkInt",
        [("ChainLevel", "Unk4")] = "unk2",
        [("ChainLevel", "Unk5")] = "unk3",
        [("ChainLevel", "Unk6")] = "unk4",
        [("ChainLevel", "Unk7")] = "unk5",
        [("Condition", "conditionProps")] = "conditionProps/cAssetPropertyList",
        [("DirectorTuning", "OrbDifficultyScale")] = "HealthPercentIncrease",
        [("DirectorTuning", "HordeDifficultyWave")] = "DamagePercentIncrease",
        [("LevelKey", "key")] = "name",
        [("Noun", "bbox")] = "cSPBoundingBox",
        [("Noun", "componentData")] = "SharedComponentData",
        [("cLabsMarker", "componentData")] = "SharedComponentData",
        [("cKeyAsset", "key")] = "entry",

        // These are one off on the server: its specialAbility1 is the hero's basic attack, and so on
        [("PlayerClass", "basicAbility")] = "specialAbility1",
        [("PlayerClass", "specialAbility1")] = "specialAbility2",
        [("PlayerClass", "specialAbility2")] = "specialAbility3",
        [("PlayerClass", "specialAbility3")] = "passiveAbility",
        [("PlayerClass", "passiveAbility")] = "sharedAbilityOffset",
    };

    /// <summary>
    /// Written as 0x1A. The server takes most of these for 0, so they must not become plain numbers without a look at
    /// what it would then do.
    /// </summary>
    private static readonly HashSet<(string Type, string Field)> Hexadecimal =
    [
        ("Noun", "assetId"),
        ("cLabsMarker", "assetOverrideId"),
        ("cAssetProperty", "type"),
        ("WeaponDef", "refId"),
    ];

    /// <summary>Lists with their numbers right in the entries. All others have one more element around each value.</summary>
    private static readonly HashSet<(string Type, string Field)> Plain = [("cAINode", "output"), ("Noun", "eliteAssetIds")];

    /// <returns>The name, or several with a slash between them for elements inside each other.</returns>
    public static string Of(string type, string field) => Different.GetValueOrDefault((type, field), field);

    public static bool IsHexadecimal(string type, string field) => Hexadecimal.Contains((type, field));

    public static bool IsPlainList(string type, string field) => Plain.Contains((type, field));
}
