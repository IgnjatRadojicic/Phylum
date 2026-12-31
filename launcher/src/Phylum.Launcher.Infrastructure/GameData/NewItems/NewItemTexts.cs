using System.Text;
using AssetData.Parser;

namespace Phylum.Launcher.Infrastructure.GameData.NewItems;

/// <summary>
/// The names and lines of the new items in one language, as a table of our own for the game. A hero's ability has all its texts in
/// one table, so those that it had already come along, out of the player's own game.
/// </summary>
internal static class NewItemTexts
{
    public const string Table = "PhylumTexts";

    private const uint TextType = 0x02FAC0B6, TextGroup = 0x02FABF01;
    private const uint IdsForEach = 0x100;

    public static ResourceKey Key { get; } = new(TextType, TextGroup, DbpfReader.FnvHash(Table));

    public static byte[] Write(NewItemList list, NewItemLines lines, Func<string, uint, string?> usual)
    {
        var text = new StringBuilder();
        foreach (var item in list.Items)
        {
            Add(item.NameId, lines.Names[item.Number]);
        }
        for (var i = 0; i < list.Abilities.Count; i++)
        {
            var ability = list.Abilities[i];
            var own = lines.Abilities[ability.Name];
            string?[] all = ability.OnlyItemLines
                ? [null, null, null, null, null, own.FirstItem, own.SecondItem]
                : [usual(ability.Hero, ability.NameId), own.Usual ?? usual(ability.Hero, ability.TextId), usual(ability.Hero, ability.ShortTextId), own.First, own.Second, own.FirstItem, own.SecondItem];
            for (var place = 0; place < all.Length; place++)
            {
                Add((uint)(i + 1) * IdsForEach + (uint)place + 1, all[place]);
            }
        }
        return [.. Encoding.UTF8.Preamble, .. Encoding.UTF8.GetBytes(text.ToString())];

        void Add(uint id, string? line)
        {
            if (!string.IsNullOrEmpty(line))
            {
                text.Append($"0x{id:x8} {line}\r\n");
            }
        }
    }
}
