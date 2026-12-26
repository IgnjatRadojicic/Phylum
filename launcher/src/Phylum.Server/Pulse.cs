using Phylum.Launcher.Application.Playing;

namespace Phylum.Server;

/// <summary>Asks the game server again and again whether it still answers. One that hangs does not end by itself, so nobody would notice.</summary>
internal sealed class Pulse(TimeProvider clock)
{
    private static readonly TimeSpan Every = TimeSpan.FromSeconds(15);

    /// <summary>So many times in a row without an answer. Once can happen on a busy computer.</summary>
    private const int MostMissed = 4;

    /// <returns>True once it hangs. False if it ended by itself.</returns>
    public async Task<bool> HangsAsync(IServerSession game, CancellationToken stop)
    {
        for (var missed = 0; missed < MostMissed;)
        {
            if (await Task.WhenAny(game.Ended, Task.Delay(Every, clock, stop)) == game.Ended)
            {
                return false;
            }
            stop.ThrowIfCancellationRequested();
            missed = await game.AnswersAsync(stop) ? 0 : missed + 1;
        }
        return !game.Ended.IsCompleted;
    }
}
