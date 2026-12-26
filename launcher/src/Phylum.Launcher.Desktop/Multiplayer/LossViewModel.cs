using CommunityToolkit.Mvvm.ComponentModel;
using CommunityToolkit.Mvvm.Input;
using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Desktop.Profiles;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Desktop.Multiplayer;

/// <summary>Something is missing after a visit. The window asks above every page whether to bring it back.</summary>
internal sealed partial class LossViewModel(Profile profile, VisitLoss loss, ProfilesViewModel profiles, Action<string?> done) : ObservableObject
{
    public string Text => $"{profile.Name} came back from the visit with less: {SaveTexts.Of(loss)}. Bring back the progress from before the visit? What you won there would be gone, but a copy is kept.";

    [ObservableProperty]
    public partial string? Problem { get; private set; }

    [RelayCommand]
    private async Task Restore()
    {
        Problem = await profiles.RestoreAsync(profile, loss.Before);
        if (Problem is null)
        {
            done("Your progress from before the visit is back.");
        }
    }

    [RelayCommand]
    private void Keep() => done(null);
}
