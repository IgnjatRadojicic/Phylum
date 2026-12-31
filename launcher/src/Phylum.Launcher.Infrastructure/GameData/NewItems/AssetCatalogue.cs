using System.Runtime.InteropServices;
using System.Text;
using AssetData.Parser;

namespace Phylum.Launcher.Infrastructure.GameData.NewItems;

/// <summary>
/// The game's own list of its assets (catalog_131.bin). It finds none that the list does not name, so our package holds the
/// player's list with a few more lines.
/// </summary>
internal static class AssetCatalogue
{
    public static readonly ResourceKey Key = new(0x2699C284, 0, 0xDF1FD552);

    private const int EntrySize = 40;

    /// <summary>In an entry: a text each, not there if it is 0.</summary>
    private static readonly int[] TextsAt = [0, 28];
    private const int ListAt = 32;

    /// <param name="like">An asset of the same kind. Its entry is the pattern for the new ones.</param>
    /// <exception cref="InvalidDataException">The list is not as we know it.</exception>
    public static byte[] Extend(byte[] catalogue, string like, IReadOnlyCollection<string> names)
    {
        var count = BitConverter.ToInt32(catalogue, 4);
        var textsStart = 8 + (long)EntrySize * count;
        if (count < 0 || textsStart > catalogue.Length)
        {
            throw Unknown();
        }
        var entries = catalogue.AsSpan(8, EntrySize * count);
        var texts = catalogue.AsSpan((int)textsStart);
        var (pattern, about) = Find(entries, texts, like);

        using var extended = new MemoryStream();
        extended.Write(catalogue.AsSpan(0, 4));
        extended.Write(BitConverter.GetBytes(count + names.Count));
        extended.Write(entries);
        for (var i = 0; i < names.Count; i++)
        {
            extended.Write(pattern);
        }
        extended.Write(texts);
        foreach (var name in names)
        {
            extended.Write(Encoding.ASCII.GetBytes($"{name}\0{about}\0"));
        }
        return extended.ToArray();
    }

    /// <summary>The texts follow in the order of the entries, without their places. So the way to one leads past all before it.</summary>
    private static (byte[] Entry, string About) Find(ReadOnlySpan<byte> entries, ReadOnlySpan<byte> texts, string like)
    {
        (byte[], string)? found = null;
        for (var rest = entries; rest.Length > 0; rest = rest[EntrySize..])
        {
            var entry = rest[..EntrySize];
            var own = new List<string>();
            foreach (var at in TextsAt)
            {
                if (Number(entry[at..]) != 0)
                {
                    own.Add(TakeText(ref texts));
                }
            }
            if (Number(entry[ListAt..]) != 0)
            {
                var parts = checked((int)Number(entry[(ListAt + 4)..]));
                var isThere = parts <= texts.Length / 4 ? MemoryMarshal.Cast<byte, uint>(texts[..(4 * parts)]).ToArray() : throw Unknown();
                texts = texts[(4 * parts)..];
                foreach (var one in isThere)
                {
                    if (one != 0)
                    {
                        TakeText(ref texts);
                    }
                }
            }
            if (own is [var name, var about] && name.Equals(like, StringComparison.OrdinalIgnoreCase))
            {
                found = (entry.ToArray(), about);
            }
        }
        return texts.IsEmpty && found is { } pattern ? pattern : throw Unknown();
    }

    private static uint Number(ReadOnlySpan<byte> at) => BitConverter.ToUInt32(at);

    private static string TakeText(ref ReadOnlySpan<byte> texts)
    {
        var end = texts.IndexOf((byte)0);
        if (end < 0)
        {
            throw Unknown();
        }
        var text = Encoding.ASCII.GetString(texts[..end]);
        texts = texts[(end + 1)..];
        return text;
    }

    private static InvalidDataException Unknown() => new("The game's list of assets has another form.");
}
