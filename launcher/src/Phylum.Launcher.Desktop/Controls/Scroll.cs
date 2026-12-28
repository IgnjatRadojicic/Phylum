using Avalonia;
using Avalonia.Controls;

namespace Phylum.Launcher.Desktop.Controls;

/// <summary>
/// Begins at the top again when something else is shown. One scroll area is used for all pages of a kind, and without this
/// it stays where the last page was left.
/// </summary>
internal sealed class Scroll : AvaloniaObject
{
    public static readonly AttachedProperty<object?> ShownProperty = AvaloniaProperty.RegisterAttached<Scroll, ScrollViewer, object?>("Shown");

    static Scroll() => ShownProperty.Changed.AddClassHandler<ScrollViewer>((area, _) => area.ScrollToHome());

    public static object? GetShown(ScrollViewer area) => area.GetValue(ShownProperty);

    public static void SetShown(ScrollViewer area, object? value) => area.SetValue(ShownProperty, value);
}
