using System.Security.Cryptography;
using System.Text;

namespace Phylum.Panel.Accounts;

/// <summary>
/// Shows that whoever makes the first account is the host: the code is only in this program's own log, which nobody else can read. Without it the
/// first to open the page would own the server, and that may be another user of this computer.
/// </summary>
internal sealed partial class SetupCode(ILogger<SetupCode> logger)
{
    private const int Tries = 5, Length = 12;

    /// <summary>Without those that look alike.</summary>
    private const string Letters = "ABCDEFGHJKMNPQRSTUVWXYZ23456789";

    private readonly Lock _gate = new();
    private string? _code;
    private int _wrong;

    /// <summary>Writes it into the log, unless it is there already.</summary>
    public void Show()
    {
        lock (_gate)
        {
            if (_code is null)
            {
                _code = RandomNumberGenerator.GetString(Letters, Length);
                _wrong = 0;
                LogCode(string.Join('-', _code.Chunk(4).Select(part => new string(part))));
            }
        }
    }

    public bool IsRight(string? typed)
    {
        var letters = Encoding.UTF8.GetBytes(string.Concat((typed ?? "").Where(char.IsAsciiLetterOrDigit)).ToUpperInvariant());
        lock (_gate)
        {
            if (_code is not null && CryptographicOperations.FixedTimeEquals(letters, Encoding.UTF8.GetBytes(_code)))
            {
                return true;
            }
            if (++_wrong >= Tries)
            {
                _code = null;  // Whoever guesses begins anew
            }
        }
        Show();
        return false;
    }

    /// <summary>It is good for one account.</summary>
    public void Use()
    {
        lock (_gate)
        {
            _code = null;
        }
    }

    [LoggerMessage(LogLevel.Warning, "Nobody can sign in yet. Open the panel in your browser and make your account with this code: {Code}")]
    private partial void LogCode(string code);
}
