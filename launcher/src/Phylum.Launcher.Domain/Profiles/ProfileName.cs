using System.Diagnostics.CodeAnalysis;

namespace Phylum.Launcher.Domain.Profiles;

/// <summary>The name a player goes by. Two names that differ only in case count as the same.</summary>
public sealed class ProfileName : IEquatable<ProfileName>
{
    public const int MaxLength = 20;

    private ProfileName(string value) => Value = value;

    public string Value { get; }

    /// <summary>Takes letters, digits, single spaces, '-' and '_'. Spaces around the name are dropped.</summary>
    public static bool TryCreate(string? text, [NotNullWhen(true)] out ProfileName? name)
    {
        var trimmed = text?.Trim() ?? "";
        var isValid = trimmed.Length is > 0 and <= MaxLength
            && trimmed.All(c => char.IsAsciiLetterOrDigit(c) || c is ' ' or '-' or '_')
            && !trimmed.Contains("  ", StringComparison.Ordinal);
        name = isValid ? new ProfileName(trimmed) : null;
        return isValid;
    }

    /// <summary>The same name with a number behind it, shortened if it would get too long.</summary>
    public ProfileName WithNumber(int number)
    {
        var ending = $" {number}";
        var start = Value.Length + ending.Length <= MaxLength ? Value : Value[..(MaxLength - ending.Length)].TrimEnd();
        return new ProfileName(start + ending);
    }

    public bool Equals(ProfileName? other) =>
        other is not null && string.Equals(Value, other.Value, StringComparison.OrdinalIgnoreCase);

    public override bool Equals(object? obj) => Equals(obj as ProfileName);

    public override int GetHashCode() => StringComparer.OrdinalIgnoreCase.GetHashCode(Value);

    public override string ToString() => Value;
}
