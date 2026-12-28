using System.Buffers.Binary;
using Phylum.Launcher.Application.Friends;

namespace Phylum.Launcher.Infrastructure.Friends;

/// <summary>The host's side of the question into which fleet a player wants. They see how it changes while they think.</summary>
/// <param name="now">The fleets as they are right now.</param>
internal sealed class FleetChoice(Wire wire, Func<IReadOnlyList<FleetInfo>> now, int? last)
{
    /// <summary>After a crash the next one is there within seconds.</summary>
    public TimeSpan FleetComes { get; init; } = TimeSpan.FromSeconds(30);

    private static readonly TimeSpan Look = TimeSpan.FromSeconds(1);

    /// <summary>Nobody needs more. One who sends nothing but choices would keep us busy.</summary>
    private const int MostTries = 50;

    private int _tries;

    /// <param name="isAgain">What they chose before did not work.</param>
    /// <returns>Null if there is nothing to choose: no fleet at all, or a single one that is full.</returns>
    /// <exception cref="IOException">They are gone, or make no sense.</exception>
    public async Task<int?> AskAsync(bool isAgain, CancellationToken cancellation)
    {
        for (var waited = TimeSpan.Zero; now().Count == 0; waited += Look)
        {
            if (waited >= FleetComes)
            {
                return null;
            }
            await Task.Delay(Look, cancellation);
        }
        if (now() is [var only])
        {
            return only.IsFull ? null : only.Id;
        }
        if (++_tries > MostTries)
        {
            throw new WireException("The other launcher chooses without an end.");
        }
        var shown = Wire.Pack(new FleetNews(now(), last, IsQuestion: true, isAgain));
        await wire.SendAsync(MessageKind.Fleets, shown, cancellation);
        shown = News();
        var choice = wire.ReceiveAsync(MessageKind.Choose, cancellation);
        while (await Task.WhenAny(choice, Task.Delay(Look, cancellation)) != choice)
        {
            cancellation.ThrowIfCancellationRequested();
            if (News() is var news && !news.AsSpan().SequenceEqual(shown))
            {
                await wire.SendAsync(MessageKind.Fleets, shown = news, cancellation);
            }
        }
        var chosen = await choice;
        return chosen.Length == sizeof(int) ? BinaryPrimitives.ReadInt32BigEndian(chosen) : throw new WireException("The other launcher chose nothing.");

        byte[] News() => Wire.Pack(new FleetNews(now(), last, IsQuestion: false, isAgain));
    }
}
