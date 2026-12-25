using Avalonia.Controls.ApplicationLifetimes;

namespace Phylum.Launcher.Desktop.Services;

internal sealed class WindowLinkOpener : ILinkOpener
{
    public Task<bool> OpenAsync(Uri link) =>
        (Avalonia.Application.Current?.ApplicationLifetime as IClassicDesktopStyleApplicationLifetime)?.MainWindow?.Launcher.LaunchUriAsync(link)
        ?? Task.FromResult(false);
}
