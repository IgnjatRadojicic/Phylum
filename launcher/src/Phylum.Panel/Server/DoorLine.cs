using System.Net.Sockets;
using System.Text.Json;
using System.Text.Json.Serialization.Metadata;
using Phylum.Server;

namespace Phylum.Panel.Server;

/// <summary>The panel's end of the line to the door, for orders and settings. Nobody is there while the server is off.</summary>
internal sealed class DoorLine(string place)
{
    private static readonly TimeSpan Patience = TimeSpan.FromSeconds(10);

    /// <param name="order">Its first word has to be one of <see cref="DeskTalk.Orders"/>: the settings do not go this way.</param>
    /// <returns>Null if the server is off or does not answer.</returns>
    public async Task<string?> OrderAsync(IReadOnlyList<string> order, Giver by, CancellationToken cancellation)
    {
        if (order.Count == 0 || !DeskTalk.Orders.Contains(order[0]))
        {
            throw new ArgumentException("No such order", nameof(order));
        }
        return await AskAsync(order, by, cancellation);
    }

    /// <param name="wanted">Null: only ask how they are.</param>
    /// <returns>Null if the server is off or does not answer.</returns>
    public async Task<SettingsAnswer?> SettingsAsync(HostSettings? wanted, Giver by, CancellationToken cancellation)
    {
        return await AskAsync(wanted is null ? [DeskTalk.Settings] : [DeskTalk.Settings, JsonSerializer.Serialize(wanted, DeskJson.Default.HostSettings)], DeskJson.Default.SettingsAnswer, by, cancellation);
    }

    public Task<PlayersAnswer?> PlayersAsync(PlayersQuestion question, Giver by, CancellationToken cancellation) =>
        AskAsync([DeskTalk.Players, JsonSerializer.Serialize(question, DeskJson.Default.PlayersQuestion)], DeskJson.Default.PlayersAnswer, by, cancellation);

    /// <returns>Whether the server is there, and all about this player. Null if nobody has the name.</returns>
    public async Task<(bool IsOn, PlayerPage? Page)> PlayerAsync(string name, Giver by, CancellationToken cancellation)
    {
        try
        {
            return await AskAsync([DeskTalk.Player, OneWord(name)], by, cancellation) is { } answer ? (true, JsonSerializer.Deserialize(answer, DeskJson.Default.PlayerPage)) : (false, null);
        }
        catch (JsonException)
        {
            return (false, null);
        }
    }

    /// <summary>What somebody had before their last visits.</summary>
    public Task<IReadOnlyList<EarlierView>?> EarlierAsync(string name, Giver by, CancellationToken cancellation) => AskAsync([DeskTalk.Earlier, OneWord(name)], DeskJson.Default.IReadOnlyListEarlierView, by, cancellation);

    /// <summary>The heroes and items of a player.</summary>
    public Task<BelongingsAnswer?> BelongingsAsync(string name, Giver by, CancellationToken cancellation) => AskAsync([DeskTalk.Belongings, OneWord(name)], DeskJson.Default.BelongingsAnswer, by, cancellation);

    /// <param name="order">One of the three about backups, and the name of one if it needs that.</param>
    /// <returns>Null if the server is off, or does not do that.</returns>
    public Task<BackupsAnswer?> BackupsAsync(IReadOnlyList<string> order, Giver by, CancellationToken cancellation) => AskAsync([.. order.Select(OneWord)], DeskJson.Default.BackupsAnswer, by, cancellation);

    /// <summary>A name comes from a page's address here, and must not become a second order.</summary>
    private static string OneWord(string text) => string.Concat(text.Where(letter => !char.IsControl(letter)));

    private async Task<T?> AskAsync<T>(IReadOnlyList<string> order, JsonTypeInfo<T> kind, Giver by, CancellationToken cancellation) where T : class
    {
        try
        {
            return await AskAsync(order, by, cancellation) is { } answer ? JsonSerializer.Deserialize(answer, kind) : null;
        }
        catch (JsonException)
        {
            return null;  // It could not, and its log says why
        }
    }

    private async Task<string?> AskAsync(IReadOnlyList<string> order, Giver by, CancellationToken cancellation)
    {
        using var time = CancellationTokenSource.CreateLinkedTokenSource(cancellation);
        time.CancelAfter(Patience);
        try
        {
            return await DeskTalk.AskAsync(place, [DeskTalk.As, by.IsAdmin ? DeskTalk.Admin : DeskTalk.Moderator, OneWord(by.Name), .. order], time.Token) is { Length: > 0 } answer ? answer : null;
        }
        catch (Exception fault) when (fault is SocketException or IOException or OperationCanceledException && !cancellation.IsCancellationRequested)
        {
            return null;
        }
    }
}
