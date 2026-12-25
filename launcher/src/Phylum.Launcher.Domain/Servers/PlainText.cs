namespace Phylum.Launcher.Domain.Servers;

/// <summary>Text that a stranger's server may show: nothing invisible, and nothing that turns or covers the text beside it.</summary>
internal static class PlainText
{
    /// <summary>The text without the spaces around it, or null if it holds anything but letters, digits, punctuation, symbols and spaces.</summary>
    public static string? Clean(string? text, int maxLength)
    {
        var trimmed = text?.Trim() ?? "";
        return trimmed.Length <= maxLength && trimmed.All(IsPlain) ? trimmed : null;
    }

    private static bool IsPlain(char c) => char.IsLetterOrDigit(c) || char.IsPunctuation(c) || char.IsSymbol(c) || c == ' ';
}
