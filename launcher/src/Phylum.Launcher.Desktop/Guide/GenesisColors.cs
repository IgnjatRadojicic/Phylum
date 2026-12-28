using System.Globalization;
using Avalonia;
using Avalonia.Data.Converters;
using Avalonia.Media;
using Phylum.Launcher.Domain.Guide;

namespace Phylum.Launcher.Desktop.Guide;

/// <summary>Each genesis has its color in the game. These make a brush of it for the pages: XAML names one as <c>x:Static</c>.</summary>
internal sealed class GenesisColors(Func<Color, IBrush> brush) : IValueConverter
{
    /// <summary>For letters, lines and bars.</summary>
    public static GenesisColors Plain { get; } = new(color => new SolidColorBrush(color));

    /// <summary>Behind a label.</summary>
    public static GenesisColors Faint { get; } = new(color => new SolidColorBrush(color, .16));

    /// <summary>Behind a creature, as if it stood in light.</summary>
    public static GenesisColors Light { get; } = new(color => new RadialGradientBrush
    {
        Center = new RelativePoint(.5, .55, RelativeUnit.Relative),
        GradientOrigin = new RelativePoint(.5, .55, RelativeUnit.Relative),
        RadiusX = new RelativeScalar(.75, RelativeUnit.Relative),
        RadiusY = new RelativeScalar(.75, RelativeUnit.Relative),
        GradientStops = { new GradientStop(With(color, .42), 0), new GradientStop(With(color, .05), 1) },
    });

    /// <summary>Behind the head of a page. It fades out to the right.</summary>
    public static GenesisColors Band { get; } = new(color => new LinearGradientBrush
    {
        StartPoint = new RelativePoint(0, 0, RelativeUnit.Relative),
        EndPoint = new RelativePoint(1, 1, RelativeUnit.Relative),
        GradientStops = { new GradientStop(With(color, .38), 0), new GradientStop(With(color, .10), .55), new GradientStop(With(color, .02), 1) },
    });

    private readonly Dictionary<Color, IBrush> _made = [];

    public object Convert(object? value, Type targetType, object? parameter, CultureInfo culture)
    {
        var color = ColorOf(value as Genesis?);
        if (!_made.TryGetValue(color, out var made))
        {
            _made[color] = made = brush(color);
        }
        return made;
    }

    public object ConvertBack(object? value, Type targetType, object? parameter, CultureInfo culture) => throw new NotSupportedException();

    private static Color ColorOf(Genesis? genesis) => Color.Parse(genesis switch
    {
        Genesis.Bio => "#7ED348",
        Genesis.Cyber => "#F0C63A",
        Genesis.Necro => "#B57BF2",
        Genesis.Plasma => "#FF7A45",
        Genesis.Quantum => "#55AEFF",
        _ => "#9DB1BC",
    });

    private static Color With(Color color, double opacity) => new((byte)(opacity * 255), color.R, color.G, color.B);
}
