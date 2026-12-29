using System.Collections.Concurrent;
using System.Security.Cryptography;
using Microsoft.Extensions.Logging;
using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Domain.Profiles;
using Phylum.Launcher.Infrastructure.Profiles;

namespace Phylum.Fleets;

/// <summary>The fleet's copies of the saves of those who play here. The door has the real ones, and gets news while they play.</summary>
internal sealed partial class FleetShelf(ISaveStore saves, LeftoverPictures pictures, FleetWire wire, TimeSpan every, ILogger logger) : IDisposable
{
    /// <summary>If this fleet crashes, its players lose no more than this.</summary>
    public static readonly TimeSpan Usual = TimeSpan.FromSeconds(20);

    /// <summary>A hero may be edited at this very moment: its pictures are there before its save is.</summary>
    private static readonly TimeSpan PicturesStay = TimeSpan.FromMinutes(15);

    private readonly ConcurrentDictionary<SaveKey, Copy> _copies = [];
    private readonly SemaphoreSlim _oneAtATime = new(1);

    /// <summary>Done once everything that the door has sent so far lies here.</summary>
    public Task Arrived { get; private set; } = Task.CompletedTask;

    public bool Has(SaveKey save) => _copies.ContainsKey(save);

    public void Dispose() => _oneAtATime.Dispose();

    /// <summary>Something from the door. Only whoever reads the wire calls this, so one comes after the other, and none has to wait for the disk.</summary>
    public void Take(FleetMessage kind, byte[] content)
    {
        Arrived = kind == FleetMessage.Look
            ? AfterAsync(Arrived, () => saves.KeepLookAsync(FleetWire.ReadLook(content).Look, CancellationToken.None))
            : AfterAsync(Arrived, () => FleetWire.ReadSave(content) is var (save, whole) ? PutAsync(save, whole) : Task.CompletedTask);

        async Task AfterAsync(Task earlier, Func<Task> store)
        {
            await earlier;
            try
            {
                await store();
            }
            catch (Exception fault) when (fault is IOException or UnauthorizedAccessException)
            {
                LogNotStored(fault);  // Such as a full disk. The player is not let in without it
            }
        }
    }

    /// <summary>Sends the door what is new, with the looks that it does not have.</summary>
    public async Task BringBackAsync(SaveKey save)
    {
        await _oneAtATime.WaitAsync();
        try
        {
            if (!_copies.TryGetValue(save, out var copy) || await saves.ReadAsync(save, CancellationToken.None) is not { } content
                || SHA256.HashData(content) is var hash && hash.AsSpan().SequenceEqual(copy.Hash))
            {
                return;
            }
            if (content.Length > FleetWire.LargestSave)
            {
                copy.Hash = hash;  // Told once. The door would hang up, on everybody who is here
                throw new InvalidDataException($"It has {content.Length} bytes.");
            }
            var news = saves.LooksOf(content).Where(id => !copy.Looks.Contains(id)).ToList();
            foreach (var id in news.Take(FleetWire.MostNewLooks))
            {
                if (await saves.ReadLookAsync(id, CancellationToken.None) is { } look)
                {
                    wire.SendLook(save, look);
                    copy.Looks.Add(id);
                }
            }
            wire.SendSave(save, content);
            copy.Hash = news.TrueForAll(copy.Looks.Contains) ? hash : [];  // Else once more, when the rest is there
        }
        catch (Exception fault) when (fault is IOException or UnauthorizedAccessException or InvalidDataException)
        {
            LogNotRead(fault, save.Value);
        }
        finally
        {
            _oneAtATime.Release();
        }
    }

    public async Task BringAllBackAsync()
    {
        foreach (var save in _copies.Keys)
        {
            await BringBackAsync(save);
        }
    }

    /// <summary>The door has it. Whoever breaks in here later finds nothing of theirs.</summary>
    public async Task ForgetAsync(SaveKey save)
    {
        await _oneAtATime.WaitAsync();
        try
        {
            _copies.TryRemove(save, out _);
            await saves.DeleteAsync(save, CancellationToken.None);
        }
        catch (Exception fault) when (fault is IOException or UnauthorizedAccessException)
        {
            LogNotRead(fault, save.Value);
        }
        finally
        {
            _oneAtATime.Release();
        }
        await ClearAsync();
    }

    private async Task ClearAsync()
    {
        await _oneAtATime.WaitAsync();  // Not while a save arrives whose pictures are here already
        try
        {
            await pictures.ClearAsync(PicturesStay, CancellationToken.None);
        }
        catch (Exception fault) when (fault is IOException or UnauthorizedAccessException or InvalidDataException)
        {
            LogNotCleared(fault);
        }
        finally
        {
            _oneAtATime.Release();
        }
    }

    public async Task WatchAsync(CancellationToken stop)
    {
        using var timer = new PeriodicTimer(every);
        try
        {
            for (var cleared = Environment.TickCount64; await timer.WaitForNextTickAsync(stop);)
            {
                await BringAllBackAsync();
                if (Environment.TickCount64 - cleared > PicturesStay.TotalMilliseconds)  // Players may stay all day, and leave pictures with each edit
                {
                    cleared = Environment.TickCount64;
                    await ClearAsync();
                }
            }
        }
        catch (OperationCanceledException)
        {
            // The fleet ends, and brings everything back once more
        }
    }

    private async Task PutAsync(SaveKey save, byte[] content)
    {
        await _oneAtATime.WaitAsync();
        try
        {
            if (content.Length == 0)
            {
                await saves.DeleteAsync(save, CancellationToken.None);  // A new player. What may lie here is from another life
                _copies[save] = new Copy([], []);
                return;
            }
            await saves.WriteAsync(save, content, CancellationToken.None);
            _copies[save] = new Copy(SHA256.HashData(content), [.. saves.LooksOf(content)]);
        }
        finally
        {
            _oneAtATime.Release();
        }
    }

    private sealed class Copy(byte[] hash, HashSet<HeroLookId> looks)
    {
        /// <summary>Of what the door has.</summary>
        public byte[] Hash { get; set; } = hash;

        public HashSet<HeroLookId> Looks => looks;
    }

    [LoggerMessage(LogLevel.Error, "What the door sent could not be stored here")]
    private partial void LogNotStored(Exception fault);

    [LoggerMessage(LogLevel.Warning, "Pictures that nobody needs could not be cleared away")]
    private partial void LogNotCleared(Exception fault);

    [LoggerMessage(LogLevel.Error, "The copy of the save {Save} could not be read or cleared away")]
    private partial void LogNotRead(Exception fault, string save);
}
