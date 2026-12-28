using Avalonia.Platform;

namespace Phylum.Launcher.Desktop.Guide;

/// <summary>One piece of a text in Assets/Guide.</summary>
internal abstract record GuideBlock(string Text);

internal sealed record Heading(string Text) : GuideBlock(Text);

internal sealed record SmallHeading(string Text) : GuideBlock(Text);

internal sealed record Paragraph(string Text) : GuideBlock(Text);

/// <param name="Mark">A number with its dot, or a bullet.</param>
internal sealed record Point(string Mark, string Text) : GuideBlock(Text);

/// <summary>Something to type into a terminal.</summary>
internal sealed record Typed(string Text) : GuideBlock(Text);

internal sealed record Link(string Text, Uri Address) : GuideBlock(Text);

/// <summary>
/// Reads the little of Markdown that our texts use, so that they can be read on GitHub as well: headings, paragraphs, points,
/// commands with four spaces before them, and links on a line of their own.
/// </summary>
internal static class GuideText
{
    public static IReadOnlyList<GuideBlock> Load(string name)
    {
        using var reader = new StreamReader(AssetLoader.Open(new Uri($"avares://Phylum/Assets/Guide/{name}.md")));
        return [.. Read(reader.ReadToEnd())];
    }

    private static IEnumerable<GuideBlock> Read(string text)
    {
        var typed = new List<string>();
        foreach (var line in text.ReplaceLineEndings("\n").Split('\n'))
        {
            if (line.StartsWith("    ", StringComparison.Ordinal))
            {
                typed.Add(line.Trim());
                continue;
            }
            if (typed.Count > 0)
            {
                yield return new Typed(string.Join('\n', typed));
                typed.Clear();
            }
            if (line.Length > 0)
            {
                yield return ReadLine(line);
            }
        }
    }

    private static GuideBlock ReadLine(string line)
    {
        if (line.StartsWith("## ", StringComparison.Ordinal))
        {
            return new SmallHeading(line[3..]);
        }
        if (line.StartsWith("# ", StringComparison.Ordinal))
        {
            return new Heading(line[2..]);
        }
        if (line.StartsWith("- ", StringComparison.Ordinal))
        {
            return new Point("•", line[2..]);
        }
        if (char.IsAsciiDigit(line[0]) && line.IndexOf(". ", StringComparison.Ordinal) is > 0 and var dot)
        {
            return new Point(line[..(dot + 1)], line[(dot + 2)..]);
        }
        if (line[0] == '[' && line[^1] == ')' && line.IndexOf("](", StringComparison.Ordinal) is > 0 and var middle)
        {
            return new Link(line[1..middle], new Uri(line[(middle + 2)..^1]));
        }
        return new Paragraph(line);
    }
}
