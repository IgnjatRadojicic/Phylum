using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Fleets;

/// <summary>What the host wants to give to players or take from them, and is not known to be done.</summary>
internal interface IWaitingChanges
{
    /// <returns>The oldest first.</returns>
    Task<IReadOnlyList<AccountChange>> OfAsync(SaveKey save, CancellationToken cancellation);

    /// <param name="answer">Anything but <see cref="ChangeAnswer.Later"/>: it does not wait any more.</param>
    Task SettleAsync(SaveKey save, string number, ChangeAnswer answer, CancellationToken cancellation);
}
