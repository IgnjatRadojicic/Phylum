using Avalonia;
using Avalonia.Controls;

namespace Phylum.Launcher.Desktop.Controls;

/// <summary>The picture behind the Play page: a large cell with smaller ones drifting around it.</summary>
internal sealed partial class LivingScene : UserControl
{
    public static readonly StyledProperty<bool> IsLiveProperty = AvaloniaProperty.Register<LivingScene, bool>(nameof(IsLive));

    public LivingScene() => InitializeComponent();

    public bool IsLive
    {
        get => GetValue(IsLiveProperty);
        set => SetValue(IsLiveProperty, value);
    }

    protected override void OnPropertyChanged(AvaloniaPropertyChangedEventArgs change)
    {
        base.OnPropertyChanged(change);
        if (change.Property == IsLiveProperty)
        {
            Classes.Set("live", IsLive);
        }
    }
}
