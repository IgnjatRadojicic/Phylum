using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Domain.Profiles;
using Phylum.Launcher.Infrastructure;
using Phylum.Launcher.Infrastructure.Files;
using Phylum.Launcher.Infrastructure.Profiles;

namespace Phylum.Fleets;

/// <summary>
/// Which looks the saves here have, so that the pictures of the others can go. Each edit of a hero stores two of up to 300 KB, and a changed
/// game can edit all day long: without this, a few accounts could fill the disk.
/// </summary>
/// <param name="mostBytes">Of all pictures together. More are not stored, whoever they are from.</param>
internal sealed class LookLedger(LauncherFolders folders, ISaveStore saves, long mostBytes) : IDisposable
{
    /// <summary>For each player, so many stay that none of their heroes has any more: somebody may want an earlier save back.</summary>
    internal const int MostLeft = 20;

    private readonly SemaphoreSlim _loading = new(1);
    private readonly Lock _gate = new();
    private readonly Dictionary<HeroLookId, int> _uses = [];
    private readonly Dictionary<SaveKey, Queue<HeroLookId>> _left = [];
    private long _bytes;
    private bool _isLoaded;

    public void Dispose() => _loading.Dispose();

    /// <summary>Once, before anything else: reads what all saves have.</summary>
    public async Task LoadAsync()
    {
        await _loading.WaitAsync();
        try
        {
            if (_isLoaded)
            {
                return;
            }
            foreach (var path in Directory.Exists(folders.Saves) ? Directory.EnumerateFiles(folders.Saves, "*.xml") : [])
            {
                Use(saves.LooksOf(await SafeFile.ReadAsync(path, CancellationToken.None)));
            }
            _bytes = BytesNow();
            _isLoaded = true;
        }
        finally
        {
            _loading.Release();
        }
    }

    /// <summary>A save has these from now on. First this, and only then is looked whether the pictures are there: so nobody takes them away meanwhile.</summary>
    public void Use(IEnumerable<HeroLookId> looks)
    {
        lock (_gate)
        {
            foreach (var look in looks)
            {
                _uses[look] = _uses.GetValueOrDefault(look) + 1;
            }
        }
    }

    /// <summary>A save no longer has these. Their pictures go once enough newer ones of the same player have come.</summary>
    /// <param name="whose">Null if nobody ever had them, because the save was not stored.</param>
    public void Leave(SaveKey? whose, IEnumerable<HeroLookId> looks)
    {
        lock (_gate)
        {
            foreach (var look in looks)
            {
                if (_uses.GetValueOrDefault(look) is > 1 and var uses)
                {
                    _uses[look] = uses - 1;
                    continue;
                }
                _uses.Remove(look);
                if (whose is not null)
                {
                    if (!_left.TryGetValue(whose, out var left))
                    {
                        _left[whose] = left = [];
                    }
                    left.Enqueue(look);
                    while (left.Count > MostLeft)
                    {
                        Delete(left.Dequeue());
                    }
                }
            }
        }
    }

    /// <returns>Whether there is room for this look.</returns>
    public bool TryAdd(HeroLook look)
    {
        var bytes = look.Large.Length + look.Thumb.Length;
        lock (_gate)
        {
            if (_bytes + bytes > mostBytes)
            {
                _bytes = BytesNow();  // Old ones are cleared away once a day, and that is not counted here
            }
            if (_bytes + bytes > mostBytes)
            {
                return false;
            }
            _bytes += bytes;
            return true;
        }
    }

    private long BytesNow() => Directory.Exists(folders.HeroPictures) ? new DirectoryInfo(folders.HeroPictures).EnumerateFiles("*.png").Sum(file => file.Length) : 0;

    private void Delete(HeroLookId look)
    {
        if (_uses.ContainsKey(look))
        {
            return;  // Somebody has it again, or somebody else does
        }
        foreach (var path in new[] { ServerSaveStore.PictureOf(folders, look, "large"), ServerSaveStore.PictureOf(folders, look, "thumb") })
        {
            var file = new FileInfo(path);
            if (file.Exists)
            {
                _bytes -= file.Length;
                file.Delete();
            }
        }
    }
}
