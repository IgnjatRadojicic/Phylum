namespace AssetData.Parser.Catalog;

public sealed class AIDefinition : AssetCatalog
{
    protected override void Build()
    {
        Struct("AIDefinition", 640,
            ArrayStruct("ainode", "cAINode", 0),
            Key("deathAbility", 20),
            Key("deathCondition", 36),
            Key("firstAggroAbility", 52),
            Key("firstAggroAbility2", 68),
            Key("firstAlertAbility", 84),
            Key("subsequentAggroAbility", 100),
            Key("passiveAbility", 116),
            UInt32("aggroType", 120),
            CharBuffer("preAggroIdle", 124, 80),
            CharBuffer("preAggroIdle2", 204, 80),
            CharBuffer("combatIdle", 284, 80),
            UInt32("combatIdleCooldown", 364),
            CharBuffer("passiveIdle", 368, 80),
            CharBuffer("combatIdle2", 448, 80),
            Key("combatIdle2Condition", 540),
            UInt32("combatIdle2Cooldown", 544),
            CharBuffer("targetTooFar", 548, 80),
            UInt32("targetTooFarCooldown", 628),
            Bool("faceTarget", 632),
            Bool("alwaysRunAI", 633),
            Bool("randomizeCooldowns", 634),
            Float("useSecondaryStart", 636)
        );
    }
}
