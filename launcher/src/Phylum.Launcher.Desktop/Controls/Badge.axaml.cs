using Avalonia;
using Avalonia.Controls;
using Avalonia.Media.Imaging;

namespace Phylum.Launcher.Desktop.Controls;

/// <summary>Somebody's picture, or the first letter of their name if they have none.</summary>
internal sealed partial class Badge : UserControl
{
    public static readonly StyledProperty<Bitmap?> ImageProperty = AvaloniaProperty.Register<Badge, Bitmap?>(nameof(Image));
    public static readonly StyledProperty<string?> CaptionProperty = AvaloniaProperty.Register<Badge, string?>(nameof(Caption));
    public static readonly DirectProperty<Badge, string> InitialProperty = AvaloniaProperty.RegisterDirect<Badge, string>(nameof(Initial), badge => badge.Initial);

    public Badge() => InitializeComponent();

    public Bitmap? Image
    {
        get => GetValue(ImageProperty);
        set => SetValue(ImageProperty, value);
    }

    /// <summary>The whole name.</summary>
    public string? Caption
    {
        get => GetValue(CaptionProperty);
        set => SetValue(CaptionProperty, value);
    }

    public string Initial { get; private set => SetAndRaise(InitialProperty, ref field, value); } = "";

    protected override void OnPropertyChanged(AvaloniaPropertyChangedEventArgs change)
    {
        base.OnPropertyChanged(change);
        if (change.Property == CaptionProperty)
        {
            Initial = Caption is { Length: > 0 } name ? name[..1].ToUpperInvariant() : "";
        }
    }
}
