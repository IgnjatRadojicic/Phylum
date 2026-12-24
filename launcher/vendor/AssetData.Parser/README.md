# AssetData.Parser

Reads the game's packages and the assets in them. By JeanxPereira for ReCap, MIT licence (see `LICENSE`), copied from
https://github.com/Resurrection-Capsule/AssetData.Parser at commit `a2fa1444ba7b426b1fa88cfafb0f852aa14cfaa7`:
`src/Core` and the two lists of names in `src/Assets/registries`. The rest of that repository is not needed here.

Changed by us, so that an update from there does not lose it. Our tests check the layouts against the real game:
- `AssetParser.Remaining` tells how many bytes of the last asset were not read.
- `DbpfReader.ReadEntry` gives null for damaged data. It used to give what it had, with zeros for the rest.
- `NameRegistry` keeps names with a space in them whole.
- A `Bool` is one byte. Read as four, it took in the flags beside it.
- Completed: `AIDefinition`, `ChainLevels`, `Condition`, `cDoorDef`, `cEffectEventData`, `cLabsMarker`, `PlayerClass`.
  New: `PvpLevels`.
- Texts follow the fixed part of an asset in the order of its fields, so the order was mended in `NonPlayerClass` and
  `Noun`, and the size of the fixed part in `CharacterAnimation`, `LootPrefix`, `LootSuffix`, `cPressureSwitchDef` and
  `cSwitchDef`.
- Wrong places or types: `CollisionVolumeDef`, `CrystalDef`, `cGameObjectGfxStateData`, `cThumbnailCaptureParameters`,
  `Level`, `SpaceshipTuning`.
