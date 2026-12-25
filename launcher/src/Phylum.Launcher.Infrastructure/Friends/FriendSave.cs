using System.Buffers.Binary;
using System.Globalization;
using System.Security.Cryptography;
using System.Xml.Linq;
using Phylum.Launcher.Domain.Friends;
using Phylum.Launcher.Domain.Profiles;
using Phylum.Launcher.Infrastructure.Profiles;

namespace Phylum.Launcher.Infrastructure.Friends;

/// <summary>What changes in a player's progress when it goes to another computer, and when it comes back.</summary>
internal static class FriendSave
{
    /// <summary>
    /// As it is stored at the host's. The number is a new one: each computer gives its own, and two players on one server
    /// must not have the same. Without a password only a ticket opens it.
    /// </summary>
    /// <returns>Null if this is no save. It comes from another computer.</returns>
    public static byte[]? ForHost(byte[] sent, KeyFingerprint friend, ProfileName name)
    {
        if (ServerSave.Read(sent) is not { } user)
        {
            return null;
        }
        Set(user, "name", name.Value);
        Set(user.Element("account")!, "id", NumberOf(friend).ToString(CultureInfo.InvariantCulture));
        return ServerSave.WithoutPassword(user);
    }

    /// <summary>As it is stored here again: the progress is the host's news, the rest stays ours.</summary>
    /// <param name="ours">What is here now. Null if we have never played.</param>
    /// <returns>Null if this is no save.</returns>
    public static byte[]? ForHome(byte[] returned, byte[]? ours, ProfileName name)
    {
        if (ServerSave.Read(returned) is not { } user)
        {
            return null;
        }
        var before = ours is null ? null : ServerSave.Read(ours);
        Set(user, "name", name.Value);
        if (before?.Element("account")?.Element("id")?.Value is { } number)
        {
            Set(user.Element("account")!, "id", number);
        }
        // The numbers in it are of the players over there
        user.Element("contacts")?.Remove();
        if (before?.Element("contacts") is { } contacts)
        {
            user.Add(new XElement(contacts));
        }
        return ServerSave.WithoutPassword(user);
    }

    /// <summary>Always the same for one player. The server's own are drawn by chance, so one like it is as good as impossible.</summary>
    private static uint NumberOf(KeyFingerprint friend) =>
        1_000_000_000 + BinaryPrimitives.ReadUInt32BigEndian(SHA256.HashData(friend.Value)) % 1_000_000_000;

    private static void Set(XElement parent, string name, string value)
    {
        if (parent.Element(name) is { } element)
        {
            element.SetValue(value);
        }
        else
        {
            parent.AddFirst(new XElement(name, value));
        }
    }
}
