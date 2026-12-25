using System.Diagnostics.CodeAnalysis;

namespace Phylum.Launcher.Domain.Profiles;

/// <summary>One of the pictures that Darkspore has for its players, by the game's own number.</summary>
public sealed record ProfilePicture
{
    private const int Count = 17;

    private ProfilePicture(int number) => Number = number;

    public static IReadOnlyList<ProfilePicture> All { get; } = [.. Enumerable.Range(0, Count).Select(number => new ProfilePicture(number))];

    public int Number { get; }

    public static bool TryCreate(int? number, [NotNullWhen(true)] out ProfilePicture? picture)
    {
        picture = number is >= 0 and < Count ? All[number.Value] : null;
        return picture is not null;
    }
}
