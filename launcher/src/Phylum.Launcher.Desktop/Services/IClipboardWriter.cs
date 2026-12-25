namespace Phylum.Launcher.Desktop.Services;

internal interface IClipboardWriter
{
    Task CopyAsync(string text);
}
