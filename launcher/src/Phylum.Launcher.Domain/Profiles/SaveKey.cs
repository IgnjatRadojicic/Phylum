using System.Diagnostics.CodeAnalysis;

namespace Phylum.Launcher.Domain.Profiles;

/// <summary>The account name under which the server keeps a profile's progress. It becomes a file name there.</summary>
public sealed record SaveKey
{
    private const int MaxLength = 100;

    private SaveKey(string value) => Value = value;

    public string Value { get; }

    public static SaveKey For(ProfileId id) => new($"{id}@phylum.local");

    /// <summary>Refuses everything that could lead out of the server's folder.</summary>
    public static bool TryCreate(string? text, [NotNullWhen(true)] out SaveKey? key)
    {
        var isValid = text is { Length: > 0 and <= MaxLength }
            && text.All(c => char.IsAsciiLetterOrDigit(c) || c is '@' or '.' or '-' or '_' or '+')
            && text[0] != '.' && text[^1] != '.';
        key = isValid ? new SaveKey(text!) : null;
        return isValid;
    }

    public override string ToString() => Value;
}
