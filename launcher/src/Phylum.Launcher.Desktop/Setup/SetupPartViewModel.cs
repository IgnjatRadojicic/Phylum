using CommunityToolkit.Mvvm.ComponentModel;
using Phylum.Launcher.Application.Setup;

namespace Phylum.Launcher.Desktop.Setup;

/// <summary>One part of the progress bar.</summary>
internal sealed partial class SetupPartViewModel(SetupStage stage) : ObservableObject
{
    public SetupStage Stage => stage;

    /// <summary>From 0 to 1.</summary>
    [ObservableProperty]
    public partial double Fraction { get; set; }
}
