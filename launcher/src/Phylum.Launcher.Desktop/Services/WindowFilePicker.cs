using Avalonia.Controls.ApplicationLifetimes;
using Avalonia.Platform.Storage;

namespace Phylum.Launcher.Desktop.Services;

internal sealed class WindowFilePicker : IFilePicker
{
    private static readonly FilePickerFileType Profile = new("Phylum profile") { Patterns = ["*.phylum"] };
    private static readonly FilePickerFileType Picture = new("Picture") { Patterns = ["*.png", "*.jpg", "*.jpeg"] };
    private static readonly FilePickerFileType Zip = new("Zip file") { Patterns = ["*.zip"] };

    public Task<Stream?> OpenProfileAsync() => OpenAsync("Import a profile", Profile);

    public Task<Stream?> OpenPictureAsync() => OpenAsync("Choose a picture", Picture);

    public Task<Stream?> SaveProfileAsync(string suggestedName) => SaveAsync("Export the profile", suggestedName, "phylum", Profile);

    public Task<Stream?> SaveLogsAsync() => SaveAsync("Save the logs", "phylum-logs", "zip", Zip);

    public async Task<string?> ChooseGameFolderAsync()
    {
        var folders = await Storage.OpenFolderPickerAsync(new FolderPickerOpenOptions { Title = "Choose the Darkspore folder" });
        return folders.Count > 0 ? folders[0].TryGetLocalPath() : null;
    }

    private static async Task<Stream?> OpenAsync(string title, FilePickerFileType type)
    {
        var files = await Storage.OpenFilePickerAsync(new FilePickerOpenOptions { Title = title, FileTypeFilter = [type] });
        return files.Count > 0 ? await files[0].OpenReadAsync() : null;
    }

    private static async Task<Stream?> SaveAsync(string title, string name, string extension, FilePickerFileType type)
    {
        var options = new FilePickerSaveOptions { Title = title, SuggestedFileName = name, DefaultExtension = extension, FileTypeChoices = [type] };
        return await Storage.SaveFilePickerAsync(options) is { } file ? await file.OpenWriteAsync() : null;
    }

    private static IStorageProvider Storage =>
        (Avalonia.Application.Current?.ApplicationLifetime as IClassicDesktopStyleApplicationLifetime)?.MainWindow?.StorageProvider
        ?? throw new InvalidOperationException("There is no window to ask in.");
}
