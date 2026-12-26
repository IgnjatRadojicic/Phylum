using System.Text;
using System.Xml;
using System.Xml.Linq;
using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Domain.Campaign;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Infrastructure.Profiles;

/// <summary>The game server's file for one account: a <c>user</c> with a name, a password in plain text and all progress.</summary>
internal static class ServerSave
{
    /// <summary>No document type: one from a stranger could otherwise read other files or fill the memory.</summary>
    private static readonly XmlReaderSettings Strict = new() { DtdProcessing = DtdProcessing.Prohibit, XmlResolver = null };

    /// <summary>Null if this is not a save.</summary>
    public static XElement? Read(byte[] content)
    {
        try
        {
            using var reader = XmlReader.Create(new MemoryStream(content), Strict);
            var user = XDocument.Load(reader).Root;
            // The server knows no namespaces: it would read an <account xmlns="x"> that we do not see as the account
            return user?.Name == "user" && user.Element("account") is not null && user.DescendantsAndSelf().All(element => element.Name.Namespace == XNamespace.None) ? user : null;
        }
        catch (XmlException)
        {
            return null;
        }
    }

    public static string PlayerName(XElement user) => user.Element("name")?.Value ?? "";

    public static CampaignProgress Progress(XElement user)
    {
        var account = user.Element("account");
        return new CampaignProgress(
            account?.Element("tutorial_completed")?.Value == "Y",
            int.TryParse(account?.Element("chain_progression")?.Value, out var levels) ? Math.Max(levels, 0) : 0);
    }

    public static SaveContents Contents(XElement user) => new(
        user.Element("creatures")?.Elements("creature").Count() ?? 0,
        NumberOf(user, "level"),
        NumberOf(user, "dna"),
        Progress(user));

    private static int NumberOf(XElement user, string name) => int.TryParse(user.Element("account")?.Element(name)?.Value, out var number) ? Math.Max(number, 0) : 0;

    /// <summary>Null for picture 0, which everybody has who never chose.</summary>
    public static ProfilePicture? Picture(XElement user) =>
        int.TryParse(user.Element("account")?.Element("avatar_id")?.Value, out var number) && number != 0 && ProfilePicture.TryCreate(number, out var picture) ? picture : null;

    /// <summary>The same save with an empty password: it opens an account, and players use one password in many places.</summary>
    public static byte[] WithoutPassword(XElement user)
    {
        user.Element("password")?.SetValue("");
        using var content = new MemoryStream();
        using (var writer = XmlWriter.Create(content, new XmlWriterSettings { Encoding = Encoding.Latin1, Indent = true, IndentChars = "\t" }))
        {
            user.Save(writer);
        }
        return content.ToArray();
    }
}
