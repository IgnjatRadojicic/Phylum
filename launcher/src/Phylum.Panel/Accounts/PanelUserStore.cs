using System.Security.Cryptography;
using System.Text;
using Microsoft.AspNetCore.DataProtection;
using Microsoft.AspNetCore.Identity;
using Microsoft.AspNetCore.Identity.EntityFrameworkCore;
using Microsoft.EntityFrameworkCore;

namespace Phylum.Panel.Accounts;

/// <summary>
/// Identity's own store writes the phone's secret and the emergency codes down as they are. Here whoever copies the database has neither: the
/// secret is encrypted with a key that lies in another folder, and of the codes there is only a slow hash.
/// </summary>
internal sealed partial class PanelUserStore(PanelDb db, IDataProtectionProvider protection, ILogger<PanelUserStore> logger, IdentityErrorDescriber? describer = null) : UserOnlyStore<PanelUser, PanelDb>(db, describer)
{
    private const string Encrypted = "e1:", Hashed = "h1:";

    /// <summary>A code has about 45 bits. A quick hash of that is tried through in hours, so each try has to cost something.</summary>
    private const int Rounds = 210_000, SaltLength = 16, HashLength = 32;

    // As Identity calls them in its table
    private const string Provider = "[AspNetUserStore]", SecretName = "AuthenticatorKey", CodesName = "RecoveryCodes";

    private readonly IDataProtector _protector = protection.CreateProtector("Phylum.Panel.AuthenticatorKey");

    public override Task SetAuthenticatorKeyAsync(PanelUser user, string key, CancellationToken cancellationToken) =>
        base.SetAuthenticatorKeyAsync(user, Encrypt(user.Id, key), cancellationToken);

    /// <returns>Null as well if the key that it was encrypted with is gone. Then an emergency code still lets them in.</returns>
    public override async Task<string?> GetAuthenticatorKeyAsync(PanelUser user, CancellationToken cancellationToken)
    {
        if (await base.GetAuthenticatorKeyAsync(user, cancellationToken) is not { } stored || !stored.StartsWith(Encrypted, StringComparison.Ordinal))
        {
            return null;
        }
        try
        {
            return For(user.Id).Unprotect(stored[Encrypted.Length..]);
        }
        catch (CryptographicException fault)
        {
            Log.NoKey(logger, fault);
            return null;
        }
    }

    public override Task ReplaceCodesAsync(PanelUser user, IEnumerable<string> recoveryCodes, CancellationToken cancellationToken) =>
        SetTokenAsync(user, Provider, CodesName, Hash(recoveryCodes), cancellationToken);

    public override async Task<bool> RedeemCodeAsync(PanelUser user, string code, CancellationToken cancellationToken)
    {
        if (await PartsAsync(user, cancellationToken) is not [var salt, .. var hashes])
        {
            return false;
        }
        var hash = HashOf(code, Convert.FromBase64String(salt));
        var left = hashes.Where(one => !CryptographicOperations.FixedTimeEquals(Convert.FromBase64String(one), hash)).ToList();
        if (left.Count == hashes.Length)
        {
            return false;
        }
        await SetTokenAsync(user, Provider, CodesName, Join(salt, left), cancellationToken);
        return true;
    }

    public override async Task<int> CountCodesAsync(PanelUser user, CancellationToken cancellationToken) => await PartsAsync(user, cancellationToken) is { Length: > 0 } parts ? parts.Length - 1 : 0;

    /// <summary>What was written down before there was this store.</summary>
    /// <returns>How many it was.</returns>
    public async Task<int> CloseOldOnesAsync(CancellationToken cancellation)
    {
        var old = await Context.UserTokens.Where(token => token.LoginProvider == Provider && (token.Name == SecretName && !token.Value!.StartsWith(Encrypted) || token.Name == CodesName && !token.Value!.StartsWith(Hashed)))
            .ToListAsync(cancellation);
        foreach (var token in old.Where(token => token.Value is not null))
        {
            token.Value = token.Name == SecretName ? Encrypt(token.UserId, token.Value!) : Hash(token.Value!.Split(';', StringSplitOptions.RemoveEmptyEntries));
        }
        await Context.SaveChangesAsync(cancellation);
        if (old.Count > 0)
        {
            // SQLite only marks what was there as free. This writes the file anew, without it
            await Context.Database.ExecuteSqlRawAsync("PRAGMA wal_checkpoint(TRUNCATE)", cancellation);
            await Context.Database.ExecuteSqlRawAsync("VACUUM", cancellation);
            await Context.Database.ExecuteSqlRawAsync("PRAGMA wal_checkpoint(TRUNCATE)", cancellation);
        }
        return old.Count;
    }

    /// <summary>Bound to the account: put into another one's row, it opens nothing.</summary>
    private IDataProtector For(string user) => _protector.CreateProtector(user);

    private string Encrypt(string user, string secret) => Encrypted + For(user).Protect(secret);

    private async Task<string[]> PartsAsync(PanelUser user, CancellationToken cancellation) =>
        await GetTokenAsync(user, Provider, CodesName, cancellation) is { } stored && stored.StartsWith(Hashed, StringComparison.Ordinal) ? stored[Hashed.Length..].Split(';') : [];

    /// <summary>One salt for all ten, so that looking for one is a single slow step and not ten.</summary>
    private static string Hash(IEnumerable<string> codes)
    {
        var salt = RandomNumberGenerator.GetBytes(SaltLength);
        return Join(Convert.ToBase64String(salt), codes.Select(code => Convert.ToBase64String(HashOf(code, salt))));
    }

    private static string Join(string salt, IEnumerable<string> hashes) => Hashed + string.Join(';', hashes.Prepend(salt));

    private static byte[] HashOf(string code, byte[] salt) => Rfc2898DeriveBytes.Pbkdf2(Encoding.UTF8.GetBytes(code), salt, Rounds, HashAlgorithmName.SHA512, HashLength);

    private static partial class Log
    {
        [LoggerMessage(LogLevel.Error, "A phone's secret cannot be read: the folder with the keys is not the one that it was written with. Emergency codes still work")]
        public static partial void NoKey(ILogger logger, Exception fault);
    }
}
