using Phylum.Launcher.Application.Common;
using Phylum.Launcher.Domain.Servers;

namespace Phylum.Launcher.Application.Servers;

/// <summary>The player's list of servers. Taking one off it leaves the account there alone.</summary>
public sealed class SavedServerService(ISavedServerStore store)
{
    public Task<IReadOnlyList<SavedServer>> GetAsync(CancellationToken cancellation = default) => store.LoadAsync(cancellation);

    /// <param name="address">As the admin gives it, such as <c>play.example.com</c>.</param>
    /// <param name="name">Empty: the address will do.</param>
    public async Task<Result<SavedServer, SavedServerError>> AddAsync(string? address, string? name, CancellationToken cancellation = default)
    {
        if (!ServerAddress.TryRead(address, out var place))
        {
            return SavedServerError.NoAddress;
        }
        var wanted = string.IsNullOrWhiteSpace(name) ? place.Host[..Math.Min(place.Host.Length, ServerName.MaxLength)] : name;
        if (!ServerName.TryCreate(wanted, out var valid))
        {
            return SavedServerError.InvalidName;
        }
        var servers = await store.LoadAsync(cancellation);
        if (servers.Any(server => server.IsAt(place)))
        {
            return SavedServerError.IsThere;
        }
        var added = new SavedServer(valid, place);
        await store.SaveAsync([.. servers, added], cancellation);
        return added;
    }

    public async Task RemoveAsync(SavedServer server, CancellationToken cancellation = default) =>
        await store.SaveAsync([.. (await store.LoadAsync(cancellation)).Where(other => !other.IsAt(server.Address))], cancellation);
}

public enum SavedServerError
{
    /// <summary>What was typed is no address, or a part of it is wrong.</summary>
    NoAddress,
    InvalidName,

    /// <summary>The list has it already.</summary>
    IsThere,
}
