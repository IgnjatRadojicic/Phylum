using System.Security.Cryptography;

namespace Phylum.Launcher.Infrastructure.Updates;

/// <summary>
/// The public keys of whoever may release, from the folder Keys: the daily one and the spare. They are no secret. Their other halves are on the
/// release computer and on a stick, and never on GitHub. Phylum.Release makes them.
/// </summary>
internal static class UpdateKeys
{
    /// <summary>What the project file calls each of them.</summary>
    private const string Start = "UpdateKey.";

    /// <summary>Without any, no update is taken: that is better than taking all.</summary>
    public static IReadOnlyList<ECDsa> All { get; } = [.. typeof(UpdateKeys).Assembly.GetManifestResourceNames().Where(name => name.StartsWith(Start, StringComparison.Ordinal)).Order(StringComparer.Ordinal).Select(Read)];

    private static ECDsa Read(string name)
    {
        using var reader = new StreamReader(typeof(UpdateKeys).Assembly.GetManifestResourceStream(name)!);
        var key = ECDsa.Create();
        key.ImportFromPem(reader.ReadToEnd());
        return key;
    }
}
