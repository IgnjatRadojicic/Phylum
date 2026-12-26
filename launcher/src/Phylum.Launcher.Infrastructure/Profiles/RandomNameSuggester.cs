using System.Security.Cryptography;
using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Infrastructure.Profiles;

/// <summary>One word each: the game's chat reads a name only up to the first space, as in "/invite HollowGecko".</summary>
internal sealed class RandomNameSuggester : INameSuggester
{
    internal static readonly string[] First =
        ["Amber", "Ashen", "Bright", "Cobalt", "Crimson", "Drifting", "Hollow", "Jade", "Lunar", "Pale", "Quiet", "Restless", "Rust", "Silver", "Swift", "Wild"];

    internal static readonly string[] Second =
        ["Bloom", "Coral", "Fern", "Fungus", "Gecko", "Lichen", "Mantis", "Moth", "Nautilus", "Orchid", "Polyp", "Raptor", "Root", "Seed", "Thorn", "Viper"];

    public ProfileName Suggest()
    {
        var text = $"{Pick(First)}{Pick(Second)}";
        return ProfileName.TryCreate(text, out var name) ? name : throw new InvalidOperationException($"'{text}' is no valid name.");
    }

    private static string Pick(string[] words) => words[RandomNumberGenerator.GetInt32(words.Length)];
}
