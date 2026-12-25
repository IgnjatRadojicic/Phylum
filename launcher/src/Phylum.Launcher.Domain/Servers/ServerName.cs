using System.Diagnostics.CodeAnalysis;

namespace Phylum.Launcher.Domain.Servers;

/// <summary>What a server calls itself. Anybody can take any name, so it never tells which server it is.</summary>
public sealed record ServerName
{
    public const int MaxLength = 32;

    private ServerName(string value) => Value = value;

    public string Value { get; }

    public static bool TryCreate(string? text, [NotNullWhen(true)] out ServerName? name)
    {
        name = PlainText.Clean(text, MaxLength) is { Length: > 0 } clean ? new ServerName(clean) : null;
        return name is not null;
    }

    public override string ToString() => Value;
}
