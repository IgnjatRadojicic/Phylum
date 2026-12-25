namespace Phylum.Launcher.Desktop.Services;

/// <summary>Hands a link to the program that is there for it.</summary>
internal interface ILinkOpener
{
    /// <returns>Whether there was one.</returns>
    Task<bool> OpenAsync(Uri link);
}
