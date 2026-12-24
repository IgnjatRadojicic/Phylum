namespace Phylum.Launcher.Desktop.Services;

/// <summary>Lets the player choose a file. Null if they changed their mind.</summary>
internal interface IFilePicker
{
    Task<Stream?> OpenProfileAsync();

    Task<Stream?> SaveProfileAsync(string suggestedName);
}
