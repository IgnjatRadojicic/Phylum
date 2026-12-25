using Avalonia.Controls.ApplicationLifetimes;
using Avalonia.Input.Platform;

namespace Phylum.Launcher.Desktop.Services;

internal sealed class WindowClipboardWriter : IClipboardWriter
{
    public Task CopyAsync(string text) =>
        (Avalonia.Application.Current?.ApplicationLifetime as IClassicDesktopStyleApplicationLifetime)?.MainWindow?.Clipboard?.SetTextAsync(text)
        ?? Task.CompletedTask;
}
