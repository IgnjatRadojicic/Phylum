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
