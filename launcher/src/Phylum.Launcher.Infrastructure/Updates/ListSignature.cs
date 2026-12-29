using System.Security.Cryptography;
using System.Text;

namespace Phylum.Launcher.Infrastructure.Updates;

/// <summary>
/// The signature under the list of a release's files (releases.win.json, releases.linux.json). The list has the checksum of each file, so with it
/// all of them are signed. The release program and the launcher are both built with this file.
/// </summary>
internal static class ListSignature
{
    /// <summary>What the signature's file is called: the list's name with this behind it.</summary>
    public const string Ending = ".sig";

    private static readonly HashAlgorithmName Hash = HashAlgorithmName.SHA256;

    public static string ListOf(string channel) => $"releases.{channel}.json";

    public static byte[] Sign(ECDsa key, string channel, ReadOnlySpan<byte> list) => key.SignData(Signed(channel, list), Hash);

    /// <returns>False as well if there are no keys.</returns>
    public static bool IsBy(IEnumerable<ECDsa> keys, string channel, ReadOnlySpan<byte> list, byte[] signature)
    {
        var signed = Signed(channel, list);
        return keys.Any(key => key.VerifyData(signed, signature, Hash));
    }

    /// <summary>With its name in front. Otherwise the list for Linux, which is signed as well, could be given out as the one for Windows.</summary>
    private static byte[] Signed(string channel, ReadOnlySpan<byte> list) => [.. Encoding.UTF8.GetBytes($"Phylum update {ListOf(channel)}\n"), .. list];
}
