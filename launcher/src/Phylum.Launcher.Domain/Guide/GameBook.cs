namespace Phylum.Launcher.Domain.Guide;

/// <summary>What Darkspore says about itself, read from the player's own copy: none of it is ours to hand out.</summary>
public sealed record GameBook(IReadOnlyList<Hero> Heroes, IReadOnlyList<Enemy> Enemies, IReadOnlyList<Planet> Planets, Emblems Emblems);

/// <summary>The signs that the game itself uses, each a PNG. One that is missing is not in here.</summary>
public sealed record Emblems(IReadOnlyDictionary<Genesis, ReadOnlyMemory<byte>> Genesis, IReadOnlyDictionary<HeroClass, ReadOnlyMemory<byte>> Classes);

/// <summary>What a hero or an enemy is made of. The numbers are the game's.</summary>
public enum Genesis
{
    Cyber = 0,
    Quantum = 1,
    Bio = 2,
    Plasma = 3,
    Necro = 4,
}

public enum HeroClass
{
    Sentinel = 0,
    Ravager = 1,
    Tempest = 2,
}

/// <param name="Title">The name in full, such as "Blitz, the Storm Striker".</param>
/// <param name="Variant">0 to 3: each hero comes in four, which differ in one ability and some values.</param>
/// <param name="UnlockLevel">The player's level from which on the hero can be had.</param>
public sealed record Hero(
    string Id, string Name, string Title, int Variant, Genesis Genesis, HeroClass Class, int UnlockLevel, string Story,
    HeroValues Values, IReadOnlyList<Ability> Abilities, string? PicturePath);

/// <summary>At the hero's first level, without any items.</summary>
public sealed record HeroValues(int Health, int Power, int Strength, int Dexterity, int Mind);

/// <param name="Icon">A PNG. Empty if the game has none.</param>
public sealed record Ability(AbilityKind Kind, string Name, string Text, ReadOnlyMemory<byte> Icon);

public enum AbilityKind
{
    Basic,
    Own,

    /// <summary>The one in which the four variants of a hero differ.</summary>
    Variant,

    /// <summary>Every hero of the squad can use it.</summary>
    Squad,
    Passive,
}

/// <param name="Genesis">Null for the few that have none.</param>
/// <param name="Picture">A PNG.</param>
public sealed record Enemy(string Name, EnemyKind Kind, Genesis? Genesis, string Text, IReadOnlyList<string> Details, ReadOnlyMemory<byte> Picture);

public enum EnemyKind
{
    Common,

    /// <summary>Waits at the end of a level that has no boss.</summary>
    Captain,

    /// <summary>One for each world.</summary>
    Boss,
}

/// <summary>The campaign visits each planet three times, and it gets harder.</summary>
/// <param name="Enemies">All that can be met there, over the three visits.</param>
public sealed record Planet(string Name, IReadOnlyList<Visit> Visits, IReadOnlyList<string> Enemies);

/// <param name="World">From 1 to 18, the higher the harder. Each has four levels.</param>
/// <param name="Level">Such as "1-1".</param>
/// <param name="End">Who has to be beaten at the end: the captain of this level, or the boss of the world.</param>
public sealed record Visit(int World, string Level, string End, bool IsBoss);
