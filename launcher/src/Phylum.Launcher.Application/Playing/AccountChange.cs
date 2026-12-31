using System.Security.Cryptography;

namespace Phylum.Launcher.Application.Playing;

public enum ChangeKind
{
    GiveHero,
    TakeHero,

    /// <summary>The player chooses a hero, as after a level up.</summary>
    GiveHeroPick,
    GiveItem,
    TakeItem,

    /// <summary>A unique item that is known by its name, on any part that goes with it.</summary>
    GiveNamedItem,
}

/// <summary>Something that the host gives to a player or takes from them. Only the game server can do it (docs/hostchanges.md).</summary>
/// <param name="Number">It is written into the save together with the change. So the same one can be sent again and again until it is known to be done.</param>
/// <param name="What">A hero's noun, the body part or the name (suffix) of an item to give, or the number of the player's item to take.</param>
/// <param name="Level">Of an item to give. The same for <paramref name="Rarity"/>, from 0 to 6.</param>
/// <param name="Text">What the player reads in the chat.</param>
public sealed record AccountChange(string Number, ChangeKind Kind, uint What, int Level, int Rarity, string Text)
{
    public const int NumberLength = 32;

    public static string NewNumber() => RandomNumberGenerator.GetHexString(NumberLength, lowercase: true);
}

public enum ChangeAnswer
{
    /// <summary>It is in the save.</summary>
    Done,

    /// <summary>Not during a level, or before their first visit.</summary>
    Later,

    /// <summary>A hero wears the item.</summary>
    Worn,

    /// <summary>It is their only hero.</summary>
    Last,

    /// <summary>They do not have it.</summary>
    NotThere,

    /// <summary>They have it already.</summary>
    Owned,

    /// <summary>There is no such hero, or no such item of this level and rarity.</summary>
    Unknown,

    /// <summary>There is no room for it.</summary>
    Full,
}
