using System.Buffers.Binary;
using Avalonia;
using Avalonia.Controls;
using Avalonia.Media;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Desktop.Controls;

/// <summary>Grows a cell from a profile's id: always the same one for the same profile.</summary>
internal sealed class CellAvatar : Control
{
    public static readonly StyledProperty<ProfileId> SeedProperty = AvaloniaProperty.Register<CellAvatar, ProfileId>(nameof(Seed));

    private const double Side = 100;
    private static readonly double[] Hues = [82, 192, 36, 330, 158];

    private readonly List<(Geometry Shape, IBrush Fill, IPen? Edge)> _parts = [];

    static CellAvatar() => AffectsRender<CellAvatar>(SeedProperty);

    public ProfileId Seed
    {
        get => GetValue(SeedProperty);
        set => SetValue(SeedProperty, value);
    }

    public override void Render(DrawingContext context)
    {
        if (_parts.Count == 0)
        {
            Grow();
        }
        using (context.PushTransform(Matrix.CreateScale(Bounds.Width / Side, Bounds.Height / Side)))
        {
            foreach (var (shape, fill, edge) in _parts)
            {
                context.DrawGeometry(fill, edge, shape);
            }
        }
    }

    protected override void OnPropertyChanged(AvaloniaPropertyChangedEventArgs change)
    {
        base.OnPropertyChanged(change);
        if (change.Property == SeedProperty)
        {
            _parts.Clear();
        }
    }

    private void Grow()
    {
        var random = new Growth(Seed);
        var hue = Hues[(int)(random.Next() * Hues.Length)];
        _parts.Add((Blob(random, 50, 50, 43, 9), Colour(hue, .45, .13), new Pen(Colour(hue, .75, .58), 4)));
        _parts.Add((Blob(random, 50, 50, 15, 7), Colour(hue, .8, .62), null));
        var turn = Math.Tau * random.Next();
        for (var k = 0; k < 5; k++)
        {
            var (y, x) = Math.SinCos(turn + (Math.Tau / 5 * k));
            _parts.Add((Blob(random, 50 + (27 * x), 50 + (27 * y), 3 + (5 * random.Next()), 6), Colour(hue, .55, .38 + (.06 * k)), null));
        }
    }

    /// <summary>A circle with uneven points, joined by soft curves.</summary>
    private static StreamGeometry Blob(Growth random, double x, double y, double radius, int count)
    {
        var points = new Point[count];
        for (var k = 0; k < count; k++)
        {
            var (sin, cos) = Math.SinCos(Math.Tau * k / count);
            var reach = radius * (.84 + (.32 * random.Next()));
            points[k] = new Point(x + (reach * cos), y + (reach * sin));
        }
        var shape = new StreamGeometry();
        using var drawing = shape.Open();
        drawing.BeginFigure(points[0], isFilled: true);
        for (var k = 0; k < count; k++)
        {
            var (before, here, next, after) = (points[(k + count - 1) % count], points[k], points[(k + 1) % count], points[(k + 2) % count]);
            drawing.CubicBezierTo(here + ((next - before) / 6), next - ((after - here) / 6), next);
        }
        drawing.EndFigure(isClosed: true);
        return shape;
    }

    private static SolidColorBrush Colour(double hue, double saturation, double lightness) =>
        new(new HslColor(1, hue, saturation, lightness).ToRgb());

    /// <summary>Numbers that depend on nothing but the id. <see cref="Random"/> may change between versions of .NET.</summary>
    private sealed class Growth(ProfileId seed)
    {
        private ulong _state = BinaryPrimitives.ReadUInt64LittleEndian(seed.Value.ToByteArray())
            ^ BinaryPrimitives.ReadUInt64LittleEndian(seed.Value.ToByteArray().AsSpan(8));

        public double Next()
        {
            _state += 0x9E3779B97F4A7C15;
            var mixed = (_state ^ (_state >> 30)) * 0xBF58476D1CE4E5B9;
            mixed = (mixed ^ (mixed >> 27)) * 0x94D049BB133111EB;
            return ((mixed ^ (mixed >> 31)) >> 11) / (double)(1UL << 53);
        }
    }
}
