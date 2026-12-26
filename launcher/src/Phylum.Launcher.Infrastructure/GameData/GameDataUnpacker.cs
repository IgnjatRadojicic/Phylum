using System.Runtime.ExceptionServices;
using AssetData.Parser;
using AssetData.Parser.Model;
using Microsoft.Extensions.Logging;
using Phylum.Launcher.Application.GameData;
using Phylum.Launcher.Application.Setup;
using Phylum.Launcher.Domain.Games;

namespace Phylum.Launcher.Infrastructure.GameData;

/// <summary>
/// Unpacks the game's assets and scripts for the server. It takes the place of the server's own Installer and of the
/// scripts that mended what that one lost.
/// </summary>
internal sealed partial class GameDataUnpacker(LauncherFolders folders, ILogger<GameDataUnpacker> logger) : IGameDataWriter
{
    private const string MarkName = "phylum_unpacked.txt";
    private const int Form = 1;

    /// <summary>The package has only the hashes of its folders. Any other keeps its number, as with the old unpacker.</summary>
    private static readonly Dictionary<uint, string> ScriptFolders = new[]
    {
        "Abilities", "behaviors", "lua", "LuaClient", "LuaTestScripts", "Modifiers", "PopupTip", "ServerTestScripts",
    }.ToDictionary(DbpfReader.FnvHash);

    private readonly DataMark _mark = new(Path.Combine(folders.ServerData, MarkName), Form);

    public SetupStage Stage => SetupStage.UnpackGame;

    public Task<bool> IsWrittenAsync(GameInstallation game, CancellationToken cancellation) => _mark.FitsAsync(game, cancellation);

    public async Task WriteAsync(GameInstallation game, IProgress<double> progress, CancellationToken cancellation)
    {
        var unfinished = folders.ServerData + ".unfinished";
        DeleteFolder(unfinished);
        await Task.Run(() => Unpack(game, unfinished, progress, cancellation), cancellation);

        // The server's own Installer leaves the data alone once it finds these two
        await File.WriteAllTextAsync(Path.Combine(unfinished, "version_bin.txt"), game.Version, cancellation);
        await File.WriteAllTextAsync(Path.Combine(unfinished, "scripts_are_bytecode.txt"), "1", cancellation);
        await new DataMark(Path.Combine(unfinished, MarkName), Form).WriteAsync(game, cancellation);

        DeleteFolder(folders.ServerData);
        Directory.Move(unfinished, folders.ServerData);
    }

    private void Unpack(GameInstallation game, string target, IProgress<double> progress, CancellationToken cancellation)
    {
        using var assets = GamePackage.Open(game, "AssetData_Binary");
        using var scripts = GamePackage.Open(game, "ServerData");
        var total = assets.Entries.Count + scripts.Entries.Count;
        var done = 0;
        var reported = new Lock();

        foreach (var (name, entry) in scripts.ListAssets().Zip(scripts.Entries))
        {
            cancellation.ThrowIfCancellationRequested();
            if (name.EndsWith(".lua", StringComparison.OrdinalIgnoreCase))
            {
                var folder = ScriptFolders.GetValueOrDefault(entry.Key.GroupId, $"0x{entry.Key.GroupId:X8}");
                Write(Path.Combine(target, folder, name), scripts.Read(entry));
            }
            Advance();
        }

        // One thread at a time reads the package, and all of them turn assets into text
        var options = new ParallelOptions { CancellationToken = cancellation, MaxDegreeOfParallelism = Math.Max(1, Environment.ProcessorCount / 2) };
        try
        {
            Parallel.ForEach(assets.ListAssets().Zip(assets.Entries, (name, entry) => (Name: name, Content: assets.Read(entry))), options,
                () => new AssetParser(), (asset, _, parser) =>
                {
                    WriteAsset(target, asset.Name, asset.Content, parser);
                    Advance();
                    return parser;
                }, _ => { });
        }
        catch (AggregateException all)
        {
            // What went wrong itself, such as a damaged file: whoever asked for this knows what to say about that one
            ExceptionDispatchInfo.Throw(all.Flatten().InnerExceptions[0]);
        }

        void Advance()
        {
            lock (reported)
            {
                done++;
                if (done % 100 == 0)
                {
                    progress.Report((double)done / total);
                }
            }
        }
    }

    private void WriteAsset(string target, string name, byte[] content, AssetParser parser)
    {
        var kind = name[(name.LastIndexOf('.') + 1)..];
        if (parser.GetFileType(kind) is not { } layout)
        {
            return;  // A few assets are of a kind that nobody knows, nor needs
        }
        StructValue asset;
        try
        {
            asset = (StructValue)parser.Parse(content, layout.RootStruct, layout.HeaderSize);
        }
        catch (Exception fault) when (fault is not OutOfMemoryException)
        {
            // Another version of the game may have a few that we cannot read. The rest is still worth having.
            LogUnreadable(fault, name);
            return;
        }
        if (parser.Remaining != 0)
        {
            LogPartlyRead(name, parser.Remaining);
        }
        Write(Path.Combine(target, kind.ToLowerInvariant(), name + ".xml"), System.Text.Encoding.UTF8.GetBytes(ServerXml.Write(kind, asset)));
    }

    private static void Write(string path, byte[] content)
    {
        Directory.CreateDirectory(Path.GetDirectoryName(path)!);
        File.WriteAllBytes(path, content);
    }

    private static void DeleteFolder(string folder)
    {
        if (Directory.Exists(folder))
        {
            Directory.Delete(folder, recursive: true);
        }
    }

    [LoggerMessage(LogLevel.Warning, "Cannot read the asset {Name}")]
    private partial void LogUnreadable(Exception fault, string name);

    [LoggerMessage(LogLevel.Warning, "{Count} bytes at the end of {Name} were not understood")]
    private partial void LogPartlyRead(string name, int count);
}
