using System.Globalization;
using System.Security.Cryptography;
using System.Xml.Linq;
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
    /// <param name="before">Our copy of an earlier visit, whose number they keep. Null for the first.</param>
    /// <returns>Null if this is no save. It comes from another computer.</returns>
    public static byte[]? ForHost(byte[] sent, byte[]? before, ProfileName name)
    {
        if (ServerSave.Read(sent) is not { } user)
        {
            return null;
        }
        Set(user, "name", name.Value);
        // By chance, as the server does it: one that a player could choose might be another one's
        var number = before is null ? null : ServerSave.Read(before)?.Element("account")?.Element("id")?.Value;
        Set(user.Element("account")!, "id", number ?? RandomNumberGenerator.GetInt32(1_000_000_000, int.MaxValue).ToString(CultureInfo.InvariantCulture));
        user.Element("contacts")?.Remove();  // Whom they know is not the host's business, and the numbers mean other players here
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
