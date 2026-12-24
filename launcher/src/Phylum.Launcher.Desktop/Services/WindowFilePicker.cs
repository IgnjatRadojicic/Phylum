using Avalonia.Controls.ApplicationLifetimes;
using Avalonia.Platform.Storage;

namespace Phylum.Launcher.Desktop.Services;

internal sealed class WindowFilePicker : IFilePicker
{
    private static readonly FilePickerFileType Profile = new("Phylum profile") { Patterns = ["*.phylum"] };

    public async Task<Stream?> OpenProfileAsync()
    {
        var files = await Storage.OpenFilePickerAsync(new FilePickerOpenOptions { Title = "Import a profile", FileTypeFilter = [Profile] });
        return files.Count > 0 ? await files[0].OpenReadAsync() : null;
    }

    public async Task<Stream?> SaveProfileAsync(string suggestedName)
    {
        var file = await Storage.SaveFilePickerAsync(new FilePickerSaveOptions
        {
            Title = "Export the profile",
            SuggestedFileName = suggestedName,
            DefaultExtension = "phylum",
            FileTypeChoices = [Profile],
        });
        return file is null ? null : await file.OpenWriteAsync();
    }

    public async Task<string?> ChooseGameFolderAsync()
    {
        var folders = await Storage.OpenFolderPickerAsync(new FolderPickerOpenOptions { Title = "Choose the Darkspore folder" });
        return folders.Count > 0 ? folders[0].TryGetLocalPath() : null;
    }

    private static IStorageProvider Storage =>
        (Avalonia.Application.Current?.ApplicationLifetime as IClassicDesktopStyleApplicationLifetime)?.MainWindow?.StorageProvider
        ?? throw new InvalidOperationException("There is no window to ask in.");
}
