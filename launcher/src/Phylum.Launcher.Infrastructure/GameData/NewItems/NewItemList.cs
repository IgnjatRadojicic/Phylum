using System.Text.Json;
using System.Text.Json.Serialization;

namespace Phylum.Launcher.Infrastructure.GameData.NewItems;

/// <summary>What comes with the launcher about the new items: the items, and their lines in each language of the game.</summary>
/// <param name="Looks">What the server shows for the new items, such as an effect, and what of the player's game has the look for it.</param>
/// <param name="LongerEffects">Items of the game that make effects last longer on our server, by so many percent. In the game they shorten channelling.</param>
internal sealed record NewItemList(IReadOnlyList<NewItem> Items, IReadOnlyDictionary<ushort, float> LongerEffects, IReadOnlyDictionary<string, string> Looks,
    IReadOnlyList<NewItemAbility> Abilities, IReadOnlyDictionary<string, NewItemLines> Languages)
{
    private const string ListName = "NewItems.items.json", ScriptName = "NewItems.items.lua";

    public static NewItemList Read()
    {
        using var file = Open(ListName);
        return JsonSerializer.Deserialize(file, NewItemJson.Default.NewItemList)!;
    }

    /// <summary>What the game itself has to know of the abilities, for its texts and numbers. It runs every script in its packages.</summary>
    public static byte[] ReadScript()
    {
        using var file = Open(ScriptName);
        using var script = new MemoryStream();
        file.CopyTo(script);
        return script.ToArray();
    }

    private static Stream Open(string name) => typeof(NewItemList).Assembly.GetManifestResourceStream(name)!;
}

/// <param name="Hero">The game's table with the ability's texts.</param>
/// <param name="OnlyItemLines">The game has items for it already, and only a line of theirs is new.</param>
internal sealed record NewItemAbility(string Name, string Hero, uint NameId = 0, uint TextId = 0, uint ShortTextId = 0, bool OnlyItemLines = false);

internal sealed record NewItemLines(IReadOnlyDictionary<ushort, string> Names, IReadOnlyDictionary<string, NewAbilityLines> Abilities);

/// <param name="First">What the ability does with the first item, and <paramref name="Second"/> with the second.</param>
/// <param name="FirstItem">The line on the item itself.</param>
/// <param name="Usual">What it does without one, where that changed.</param>
internal sealed record NewAbilityLines(string First, string Second, string FirstItem, string SecondItem, string? Usual = null);

[JsonSourceGenerationOptions(PropertyNamingPolicy = JsonKnownNamingPolicy.CamelCase, RespectNullableAnnotations = true, RespectRequiredConstructorParameters = true)]
[JsonSerializable(typeof(NewItemList))]
internal sealed partial class NewItemJson : JsonSerializerContext;
