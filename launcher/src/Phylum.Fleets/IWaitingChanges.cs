using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Fleets;

/// <summary>What the host wants to give to players or take from them, and is not known to be done.</summary>
internal interface IWaitingChanges
{
    /// <returns>The oldest first.</returns>
    Task<IReadOnlyList<AccountChange>> OfAsync(SaveKey save, CancellationToken cancellation);

    /// <returns>False if it is settled, or was withdrawn.</returns>
    Task<bool> IsWaitingAsync(string number, CancellationToken cancellation);

    /// <summary>These are in a save that was stored just now. So they are done, whatever was thought of them.</summary>
    Task SettleAllAsync(SaveKey save, IReadOnlyList<string> numbers, CancellationToken cancellation);

    /// <param name="answer">Anything but <see cref="ChangeAnswer.Later"/>: it does not wait any more.</param>
    Task SettleAsync(SaveKey save, string number, ChangeAnswer answer, CancellationToken cancellation);
}
