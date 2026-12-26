using Microsoft.Extensions.Logging;
using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Domain.Profiles;
using Phylum.Launcher.Infrastructure.Files;
using Phylum.Launcher.Infrastructure.Playing;
using Phylum.Launcher.Infrastructure.Friends;

namespace Phylum.Launcher.Infrastructure.Profiles;

/// <summary>
/// The game server's folder of accounts. The server keeps a player's account in memory and writes it back, so nothing
/// may be written here while that player is in the game.
/// </summary>
internal sealed partial class ServerSaveStore(LauncherFolders folders, SavesLock savesLock, LeftoverServers leftovers, ILogger<ServerSaveStore> logger) : ISaveStore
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
                && ServerSave.Read(await SafeFile.ReadAsync(path, cancellation)) is { } user)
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
        var user = ServerSave.Read(await SafeFile.ReadAsync(path, cancellation))
            ?? throw new InvalidDataException($"The save {path} is damaged.");
        return ServerSave.WithoutPassword(user);
    }

    public Task WriteAsync(SaveKey save, byte[] content, CancellationToken cancellation) =>
        SafeFile.WriteAsync(PathOf(save), content, cancellation);

    public async Task<IReadOnlyList<HeroLook>> ReadLooksAsync(byte[] save, CancellationToken cancellation)
    {
        var looks = new List<HeroLook>();
        foreach (var (_, id, version) in ServerSave.Read(save) is { } user ? ServerSave.ChangedHeroes(user) : [])
        {
            var (large, thumb) = (PictureOf(id, version, "large"), PictureOf(id, version, "thumb"));
            if (File.Exists(large) && File.Exists(thumb)
                && HeroLook.TryCreate(id, await File.ReadAllBytesAsync(large, cancellation), await File.ReadAllBytesAsync(thumb, cancellation), out var look))
            {
                looks.Add(look);
            }
            else
            {
                LogNoLook(id, version);
            }
        }
        return looks;
    }

    public async Task<byte[]> TakeLooksAsync(byte[] save, IReadOnlyList<HeroLook> looks, CancellationToken cancellation)
    {
        var user = ServerSave.Read(save) ?? throw new InvalidDataException("This is not a save.");
        var isChanged = false;
        foreach (var (hero, id, version) in ServerSave.ChangedHeroes(user).ToList())
        {
            var look = looks.FirstOrDefault(look => look.Hero == id);
            if (look is not null)
            {
                await SafeFile.WriteAsync(PictureOf(id, look.Number, "large"), look.Large, cancellation);
                await SafeFile.WriteAsync(PictureOf(id, look.Number, "thumb"), look.Thumb, cancellation);
            }
            if (look?.Number != version)
            {
                ServerSave.SetLook(hero, look?.Number);
                isChanged = true;
            }
        }
        return isChanged ? ServerSave.WithoutPassword(user) : save;
    }

    public async Task KeepCopyAsync(SaveKey save, CancellationToken cancellation)
    {
        try
        {
            if (await ReadAsync(save, cancellation) is { } now)
            {
                await Backups.KeepAsync(folders, BackupReason.BeforeRestore, save, now, cancellation);
            }
        }
        catch (InvalidDataException)
        {
            // Damaged, so there is nothing to keep
        }
    }

    public async Task<IDisposable?> HoldAsync(CancellationToken cancellation)
    {
        var hold = savesLock.TryTake();
        if (hold is not null)
        {
            try
            {
                await leftovers.CloseAsync(cancellation);  // One that a crashed launcher left still writes what it remembers
            }
            catch
            {
                hold.Dispose();
                throw;
            }
        }
        return hold;
    }

    public Task DeleteAsync(SaveKey save, CancellationToken cancellation)
    {
        Backups.DeleteAll(folders, save);
        if (Directory.Exists(folders.Saves))
        {
            File.Delete(PathOf(save));
        }
        return Task.CompletedTask;
    }

    private string PictureOf(uint hero, uint version, string size) => Path.Combine(folders.HeroPictures, FormattableString.Invariant($"{hero}_{version}_{size}.png"));

    private string PathOf(SaveKey save) => Path.Combine(folders.Saves, save.Value + Ending);

    [LoggerMessage(LogLevel.Warning, "There is no picture for the look {Version} of hero {Hero}")]
    private partial void LogNoLook(uint hero, uint version);

    [LoggerMessage(LogLevel.Warning, "Not a save, or not a name the launcher can use: {Path}")]
    private partial void LogSkipped(string path);
}
