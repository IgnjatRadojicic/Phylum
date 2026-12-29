using Microsoft.Extensions.DependencyInjection;
using Phylum.Launcher.Application.Setup;

namespace Phylum.Launcher.Desktop;

/// <summary>
/// <c>Phylum --server-files FILE</c>: makes the file with the game's data for somebody's server, without a window. docker/package/setup.sh and
/// setup.ps1 call it, and tell what came of it by the number that it ends with.
/// </summary>
internal static class ServerFiles
{
    public const string Option = "--server-files";

    /// <summary>What the scripts go by, so none of them may change.</summary>
    private const int Done = 0, OtherFault = 1, NoGame = 2, GameDamaged = 3, CannotWrite = 4;

    /// <summary>Phylum is open, and has the same folders.</summary>
    public const int IsOpen = 5;

    public static int Write(string path)
    {
        try
        {
            return WriteAsync(Path.GetFullPath(path)).GetAwaiter().GetResult();
        }
#pragma warning disable CA1031  // There is no window that could show it
        catch (Exception fault)
        {
            Console.Error.WriteLine(fault.Message);
            return OtherFault;
        }
#pragma warning restore CA1031
    }

    private static async Task<int> WriteAsync(string path)
    {
        await using var services = App.Configure();
        var unfinished = path + ".unfinished";
        SetupError? error;
        try
        {
            await using (var file = File.Create(unfinished))
            {
                error = await services.GetRequiredService<HostFilesService>().WriteAsync(file, new Shown());
            }
            if (error is null)
            {
                File.Move(unfinished, path, overwrite: true);
            }
        }
        catch (Exception fault) when (fault is IOException or UnauthorizedAccessException)
        {
            Console.Error.WriteLine(fault.Message);
            error = SetupError.CannotWrite;
        }
        finally
        {
            if (File.Exists(unfinished))
            {
                File.Delete(unfinished);
            }
        }
        return error switch
        {
            null => Done,
            SetupError.GameNotFound => NoGame,
            SetupError.GameDamaged => GameDamaged,
            SetupError.CannotWrite => CannotWrite,
            _ => OtherFault,
        };
    }

    /// <summary>Each quarter: a script shows it line by line.</summary>
    private sealed class Shown : IProgress<SetupProgress>
    {
        private (SetupStage, int) _last;

        public void Report(SetupProgress value)
        {
            var now = (value.Stage, (int)(value.Fraction * 4) * 25);
            if (now == _last)
            {
                return;
            }
            _last = now;
            Console.WriteLine(value.Stage switch
            {
                SetupStage.FindGame => "  Looking for Darkspore",
                SetupStage.UnpackGame => $"  Reading the game, {now.Item2}%",
                SetupStage.PrepareLevels => $"  Preparing the levels, {now.Item2}%",
                _ => $"  Packing, {now.Item2}%",
            });
        }
    }
}
