using Microsoft.Extensions.Logging;
using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Domain.Profiles;
using Phylum.Launcher.Infrastructure.Files;

namespace Phylum.Launcher.Infrastructure.Profiles;

/// <summary>
/// The game server's folder of accounts. The server keeps a player's account in memory and writes it back, so nothing
/// may be written here while that player is in the game.
/// </summary>
internal sealed partial class ServerSaveStore(LauncherFolders folders, ILogger<ServerSaveStore> logger) : ISaveStore
{
    private const string Ending = ".xml";

    public async Task<IReadOnlyList<SaveSummary>> ListAsync(CancellationToken cancellation)
    {
        var found = new List<SaveSummary>();
        if (!Directory.Exists(folders.Saves))
        {
            return found;
        }
        foreach (var path in Directory.EnumerateFiles(folders.Saves, "*" + Ending).Order(StringComparer.Ordinal))
        {
            if (SaveKey.TryCreate(Path.GetFileNameWithoutExtension(path), out var key)
                && ServerSave.Read(await File.ReadAllBytesAsync(path, cancellation)) is { } user)
            {
                found.Add(new SaveSummary(key, ServerSave.PlayerName(user), ServerSave.Progress(user), ServerSave.Picture(user)));
            }
            else
            {
                LogSkipped(path);
            }
        }
        return found;
    }

    public async Task<byte[]?> ReadAsync(SaveKey save, CancellationToken cancellation)
    {
        var path = PathOf(save);
        if (!File.Exists(path))
        {
            return null;
        }
        var user = ServerSave.Read(await File.ReadAllBytesAsync(path, cancellation))
            ?? throw new InvalidDataException($"The save {path} is damaged.");
        return ServerSave.WithoutPassword(user);
    }

    public Task WriteAsync(SaveKey save, byte[] content, CancellationToken cancellation) =>
        SafeFile.WriteAsync(PathOf(save), content, cancellation);

    public Task DeleteAsync(SaveKey save, CancellationToken cancellation)
    {
        if (Directory.Exists(folders.Saves))
        {
            File.Delete(PathOf(save));
        }
        return Task.CompletedTask;
    }

    private string PathOf(SaveKey save) => Path.Combine(folders.Saves, save.Value + Ending);

    [LoggerMessage(LogLevel.Warning, "Not a save, or not a name the launcher can use: {Path}")]
    private partial void LogSkipped(string path);
}
