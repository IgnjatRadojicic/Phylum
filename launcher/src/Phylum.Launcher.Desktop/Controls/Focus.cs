using Avalonia;
using Avalonia.Controls;
using Avalonia.Threading;

namespace Phylum.Launcher.Desktop.Controls;

/// <summary>Puts the cursor into a text box, with its text selected, as soon as it appears.</summary>
internal sealed class Focus : AvaloniaObject
{
    public static readonly AttachedProperty<bool> WhenProperty = AvaloniaProperty.RegisterAttached<Focus, TextBox, bool>("When");

    static Focus() => WhenProperty.Changed.AddClassHandler<TextBox>((box, change) =>
    {
        if (change.GetNewValue<bool>())
        {
            Dispatcher.UIThread.Post(() =>
            {
                box.Focus();
                box.SelectAll();
            }, DispatcherPriority.Input);
        }
    });

    public static bool GetWhen(TextBox box) => box.GetValue(WhenProperty);

    public static void SetWhen(TextBox box, bool value) => box.SetValue(WhenProperty, value);
}
