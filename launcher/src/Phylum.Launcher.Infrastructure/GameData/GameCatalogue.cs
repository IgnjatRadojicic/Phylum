using System.Text.Json;
using System.Text.Json.Serialization;

namespace Phylum.Launcher.Infrastructure.GameData;

/// <summary>What a host can give, as it lies in the folder "pictures" of a server's game data. Beside it are the pictures: heroes/NOUN.png and items/PICTURE.png.</summary>
internal sealed record GameCatalogue(IReadOnlyList<CatalogueHero> Heroes, IReadOnlyList<CatalogueItem> Items)
{
    public const string FileName = "catalogue.json", HeroFolder = "heroes", ItemFolder = "items";

    /// <returns>Null if there is none, or it is damaged.</returns>
    public static async Task<GameCatalogue?> LoadAsync(string folder, CancellationToken cancellation)
    {
        try
        {
            await using var file = File.OpenRead(Path.Combine(folder, FileName));
            return await JsonSerializer.DeserializeAsync(file, CatalogueJson.Default.GameCatalogue, cancellation);
        }
        catch (Exception fault) when (fault is IOException or UnauthorizedAccessException or JsonException)
        {
            return null;
        }
    }
}

/// <param name="Noun">The game's number for the hero.</param>
/// <param name="Name">With the variant, such as "Blitz Alpha". A save calls them the same.</param>
internal sealed record CatalogueHero(uint Noun, string Name, string Genesis, string Class);

/// <param name="Id">The body part's.</param>
/// <param name="Slot">Where it is worn, as the game calls it.</param>
/// <param name="Genesis">Whose heroes can wear it. The same for <paramref name="Classes"/>.</param>
/// <param name="From">The first item level that it comes at.</param>
/// <param name="Picture">Several items have the same one.</param>
internal sealed record CatalogueItem(int Id, string Name, string Slot, IReadOnlyList<string> Genesis, IReadOnlyList<string> Classes, int From, int To, bool IsUnique, uint Picture);

[JsonSourceGenerationOptions(PropertyNamingPolicy = JsonKnownNamingPolicy.CamelCase, RespectNullableAnnotations = true, RespectRequiredConstructorParameters = true)]
[JsonSerializable(typeof(GameCatalogue))]
internal sealed partial class CatalogueJson : JsonSerializerContext;
