using System.Security.Cryptography;
using System.Text;
using Microsoft.EntityFrameworkCore;

namespace Phylum.Panel.Accounts;

/// <summary>Links that an admin sends to somebody, who makes an account as a moderator with it. Each works once.</summary>
internal sealed class Invitations(PanelDb db, TimeProvider clock)
{
    private const string Letters = "ABCDEFGHJKMNPQRSTUVWXYZ23456789";

    /// <summary>More than 150 bits: nobody guesses that, and so a plain hash of it is enough.</summary>
    private const int Length = 32;

    public static readonly TimeSpan GoodFor = TimeSpan.FromHours(24);

    private DateTime Now => clock.GetUtcNow().UtcDateTime;

    /// <returns>With the code. It is told only now: here stays nothing that it could be read from.</returns>
    public async Task<(string Code, Invitation Invitation)> MakeAsync(string note, string madeBy, CancellationToken cancellation)
    {
        await db.Invitations.Where(one => one.EndsAt <= Now).ExecuteDeleteAsync(cancellation);
        var code = RandomNumberGenerator.GetString(Letters, Length);
        var invitation = new Invitation { Hash = HashOf(code), Note = note, MadeBy = madeBy, EndsAt = Now + GoodFor };
        db.Invitations.Add(invitation);
        await db.SaveChangesAsync(cancellation);
        return (code, invitation);
    }

    public async Task<Invitation?> FindAsync(string? code, CancellationToken cancellation)
    {
        var hash = HashOf((code ?? "").Trim());
        return await db.Invitations.AsNoTracking().FirstOrDefaultAsync(one => one.Hash == hash && one.EndsAt > Now, cancellation);
    }

    public Task<List<Invitation>> OpenAsync(CancellationToken cancellation) =>
        db.Invitations.AsNoTracking().Where(one => one.EndsAt > Now).OrderBy(one => one.EndsAt).ToListAsync(cancellation);

    /// <returns>False if it was used or taken back meanwhile.</returns>
    public async Task<bool> UseAsync(Invitation invitation) => await db.Invitations.Where(one => one.Id == invitation.Id && one.EndsAt > Now).ExecuteDeleteAsync() == 1;

    public async Task<bool> TakeBackAsync(long id, CancellationToken cancellation) => await db.Invitations.Where(one => one.Id == id).ExecuteDeleteAsync(cancellation) == 1;

    private static string HashOf(string code) => Convert.ToHexString(SHA256.HashData(Encoding.UTF8.GetBytes(code)));
}
