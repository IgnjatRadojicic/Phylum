using System.Diagnostics.CodeAnalysis;

namespace Phylum.Launcher.Domain.Servers;

/// <summary>The one or two lines a server says about itself. May be empty.</summary>
public sealed record ServerDescription
{
    public const int MaxLength = 120;
    public const int MaxLines = 2;

    public static readonly ServerDescription Empty = new("");

    private ServerDescription(string value) => Value = value;

    /// <summary>The lines are apart by a single line feed, on Windows too.</summary>
    public string Value { get; }

    public static bool TryCreate(string? text, [NotNullWhen(true)] out ServerDescription? description)
    {
        var lines = (text ?? "").Trim().ReplaceLineEndings("\n").Split('\n').Select(line => PlainText.Clean(line, MaxLength)).ToList();
        var value = string.Join('\n', lines);
        var isValid = lines.Count <= MaxLines && !lines.Contains(null) && value.Length <= MaxLength;
        description = isValid ? new ServerDescription(value) : null;
        return isValid;
    }

    public override string ToString() => Value;
}
