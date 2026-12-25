namespace Phylum.Launcher.Desktop.Services;

/// <summary>Lets the player choose a file or a folder. Null if they changed their mind.</summary>
internal interface IFilePicker
{
    Task<Stream?> OpenProfileAsync();

    Task<Stream?> SaveProfileAsync(string suggestedName);

    Task<Stream?> SaveLogsAsync();

    Task<Stream?> OpenPictureAsync();

    Task<string?> ChooseGameFolderAsync();
}
