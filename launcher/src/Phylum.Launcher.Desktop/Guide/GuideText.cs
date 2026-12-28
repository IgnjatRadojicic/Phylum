using Avalonia.Platform;

namespace Phylum.Launcher.Desktop.Guide;

/// <summary>One piece of a text in Assets/Guide.</summary>
internal abstract record GuideBlock(string Text);

/// <summary>Begins a part of its own.</summary>
internal sealed record Heading(string Text) : GuideBlock(Text);

/// <summary>A heading with all up to the next one.</summary>
internal sealed record GuidePart(string Title, IReadOnlyList<GuideBlock> Blocks);

internal sealed record SmallHeading(string Text) : GuideBlock(Text);

internal sealed record Paragraph(string Text) : GuideBlock(Text);

/// <param name="Number">Empty for one without an order.</param>
internal sealed record Point(string Number, string Text) : GuideBlock(Text)
{
    public bool HasNumber => Number.Length > 0;
}

/// <summary>Something to type into a terminal.</summary>
internal sealed record Typed(string Text) : GuideBlock(Text);

internal sealed record Link(string Text, Uri Address) : GuideBlock(Text);

/// <summary>
/// Reads the little of Markdown that our texts use, so that they can be read on GitHub as well: headings, paragraphs, points,
/// commands with four spaces before them, and links on a line of their own.
/// </summary>
internal static class GuideText
{
    public static IReadOnlyList<GuidePart> Load(string name)
    {
        using var reader = new StreamReader(AssetLoader.Open(new Uri($"avares://Phylum/Assets/Guide/{name}.md")));
        var parts = new List<(string Title, List<GuideBlock> Blocks)>();
        foreach (var block in Read(reader.ReadToEnd()))
        {
            if (block is Heading heading)
            {
                parts.Add((heading.Text, []));
            }
            else
            {
                parts[^1].Blocks.Add(block);  // Each text begins with a heading
            }
        }
        return [.. parts.Select(part => new GuidePart(part.Title, part.Blocks))];
    }

    private static IEnumerable<GuideBlock> Read(string text)
    {
        var typed = new List<string>();
        foreach (var line in text.ReplaceLineEndings("\n").Split('\n'))
        {
            if (line.StartsWith("    ", StringComparison.Ordinal))
            {
                typed.Add(line[4..].TrimEnd());  // Code has steps of its own in it
                continue;
            }
            if (typed.Count > 0 && line.Length == 0)
            {
                typed.Add("");  // Code may go on after it
                continue;
            }
            if (typed.Count > 0)
            {
                yield return new Typed(string.Join('\n', typed).TrimEnd());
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
            return new Point("", line[2..]);
        }
        // Only digits before the dot: a paragraph may well begin with a level, such as 18-4
        if (line.IndexOf(". ", StringComparison.Ordinal) is > 0 and var dot && !line.AsSpan(0, dot).ContainsAnyExceptInRange('0', '9'))
        {
            return new Point(line[..dot], line[(dot + 2)..]);
        }
        if (line[0] == '[' && line[^1] == ')' && line.IndexOf("](", StringComparison.Ordinal) is > 0 and var middle)
        {
            return new Link(line[1..middle], new Uri(line[(middle + 2)..^1]));
        }
        return new Paragraph(line);
    }
}
