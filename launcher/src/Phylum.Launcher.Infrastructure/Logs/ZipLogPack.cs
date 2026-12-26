using System.IO.Compression;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Text;
using Phylum.Launcher.Application.Games;
using Phylum.Launcher.Application.Logs;

namespace Phylum.Launcher.Infrastructure.Logs;

/// <summary>A zip file with the logs of the launcher and the server, and the game's latest crash reports.</summary>
internal sealed class ZipLogPack(LauncherFolders folders, GameService games) : ILogPack
{
    /// <summary>The end of a long log is what matters.</summary>
    private const int MaxSize = 5 * 1024 * 1024;

    private const int MaxReports = 3;

    public async Task WriteAsync(Stream target, CancellationToken cancellation)
    {
        var scrubber = LogScrubber.ForThisComputer();
        var game = await games.GetAsync(cancellation);
        await using var zip = await ZipArchive.CreateAsync(target, ZipArchiveMode.Create, leaveOpen: true, null, cancellation);
        await AddAsync(zip, "about.txt", $"""
            Phylum {Assembly.GetEntryAssembly()?.GetName().Version?.ToString(3)}
            {RuntimeInformation.OSDescription} ({RuntimeInformation.OSArchitecture})
            Darkspore {game?.Version ?? "not found"}

            """, cancellation);
        var logs = Directory.Exists(folders.Logs) ? Directory.GetFiles(folders.Logs, "*.log") : [];
        foreach (var path in logs.Concat(game is null ? [] : Reports(Path.Combine(game.Folder, "DarksporeBin"))))
        {
            await AddAsync(zip, Path.GetFileName(scrubber.Clean(path)), scrubber.Clean(await ReadEndAsync(path, cancellation)), cancellation);
        }
    }

    // Only the texts: the dumps beside them are parts of the game's memory, and nobody can clean those
    private static IEnumerable<string> Reports(string folder) => new DirectoryInfo(folder)
        .EnumerateFiles("Exception Report*.txt")
        .OrderByDescending(file => file.LastWriteTimeUtc)
        .Take(MaxReports)
        .Select(file => file.FullName);

    private static async Task<string> ReadEndAsync(string path, CancellationToken cancellation)
    {
        // The launcher and the server may be writing to theirs right now
        await using var file = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete);
        file.Position = Math.Max(0, file.Length - MaxSize);
        using var content = new MemoryStream();
        await file.CopyToAsync(content, cancellation);
        return LogText.Read(content.ToArray(), LogText.OfThisComputer);
    }

    private static async Task AddAsync(ZipArchive zip, string name, string text, CancellationToken cancellation)
    {
        await using var entry = await zip.CreateEntry(name).OpenAsync(cancellation);
        await entry.WriteAsync(Encoding.UTF8.GetBytes(text), cancellation);
    }
}
