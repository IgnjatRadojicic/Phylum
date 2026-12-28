using System.Diagnostics;
using Avalonia;
using Avalonia.Controls;
using Avalonia.Media;
using Avalonia.Threading;

namespace Phylum.Launcher.Desktop.Controls;

/// <summary>
/// The picture behind the Play page: a large cell with smaller ones drifting around it. They drift slowly, so a few
/// steps a second are enough, and none while the player is looking at another window.
/// </summary>
internal sealed partial class LivingScene : UserControl
{
    public static readonly StyledProperty<bool> IsLiveProperty = AvaloniaProperty.Register<LivingScene, bool>(nameof(IsLive));

    private const double DriftHeight = 14;

    /// <summary>The part of the drawing that always has to be seen: from above the large cell to below the lowest small one.</summary>
    private const double DrawnWidth = 1000, Top = 8, Seen = 610;

    private const double SharpestDrawing = 3;

    private static readonly TimeSpan Step = TimeSpan.FromMilliseconds(50);

    private readonly DispatcherTimer _timer;
    private readonly Stopwatch _drifted = new();
    private Window? _window;

    public LivingScene()
    {
        InitializeComponent();
        foreach (var cell in Cells.Children)
        {
            cell.RenderTransform = new TranslateTransform();
        }
        _timer = new DispatcherTimer(Step, DispatcherPriority.Background, (_, _) => Drift());
        _timer.Stop();
    }

    public bool IsLive
    {
        get => GetValue(IsLiveProperty);
        set => SetValue(IsLiveProperty, value);
    }

    protected override Size ArrangeOverride(Size finalSize)
    {
        Fit(finalSize);
        return base.ArrangeOverride(finalSize);
    }

    /// <summary>
    /// The cells keep their shape and are never cut off. What is left beside them in a wide window is sky, and the hills are
    /// drawn out over all of it.
    /// </summary>
    private void Fit(Size room)
    {
        if (room.Width <= 0 || room.Height <= 0)
        {
            return;
        }
        var scale = Math.Min(room.Height / Seen, room.Width / DrawnWidth);
        var (left, top) = ((room.Width - (DrawnWidth * scale)) / 2, room.Height - ((Top + Seen) * scale));
        World.RenderTransform = new MatrixTransform(Matrix.CreateScale(scale, scale) * Matrix.CreateTranslation(left, top));
        Hills.RenderTransform = new MatrixTransform(Matrix.CreateScale(room.Width / DrawnWidth, scale) * Matrix.CreateTranslation(0, top));
        DrawAt(scale);
    }

    /// <summary>The parts are kept as pictures, which have to be as large as they are shown, or they look soft in a large window.</summary>
    private void DrawAt(double scale)
    {
        var top = TopLevel.GetTopLevel(this);
        var zoom = top is null ? 1 : (this.TransformToVisual(top)?.M11 ?? 1) * top.RenderScaling;
        var sharp = Math.Clamp(Math.Ceiling(scale * zoom * 4) / 4, 1, SharpestDrawing);
        foreach (var part in (Control[])[.. World.Children.Where(part => part != Cells), .. Cells.Children, Hills])
        {
            if (part.CacheMode is BitmapCache cache && cache.RenderAtScale != sharp)
            {
                part.CacheMode = new BitmapCache { RenderAtScale = sharp };
            }
        }
    }

    protected override void OnAttachedToVisualTree(VisualTreeAttachmentEventArgs e)
    {
        base.OnAttachedToVisualTree(e);
        _window = TopLevel.GetTopLevel(this) as Window;
        if (_window is not null)
        {
            _window.PropertyChanged += OnWindowChanged;
        }
        Update();
    }

    protected override void OnDetachedFromVisualTree(VisualTreeAttachmentEventArgs e)
    {
        if (_window is not null)
        {
            _window.PropertyChanged -= OnWindowChanged;
        }
        _window = null;
        Update();
        base.OnDetachedFromVisualTree(e);
    }

    protected override void OnPropertyChanged(AvaloniaPropertyChangedEventArgs change)
    {
        base.OnPropertyChanged(change);
        if (change.Property == IsLiveProperty)
        {
            Update();
        }
    }

    private void OnWindowChanged(object? sender, AvaloniaPropertyChangedEventArgs change)
    {
        if (change.Property == WindowBase.IsActiveProperty)
        {
            Update();
        }
    }

    private void Update()
    {
        if (IsLive && _window is { IsActive: true })
        {
            _drifted.Start();
            _timer.Start();
        }
        else
        {
            _drifted.Stop();
            _timer.Stop();
        }
    }

    private void Drift()
    {
        for (var k = 0; k < Cells.Children.Count; k++)
        {
            var secondsPerRound = 9 + (1.7 * k);
            var phase = Math.Tau * _drifted.Elapsed.TotalSeconds / secondsPerRound;
            ((TranslateTransform)Cells.Children[k].RenderTransform!).Y = -DriftHeight / 2 * (1 - Math.Cos(phase));
        }
    }
}
