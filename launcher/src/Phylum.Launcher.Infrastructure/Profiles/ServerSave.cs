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

    /// <summary>The server's own go five deep. Each line is indented by its depth when it is written, so a deep one of a few KB would fill the memory.</summary>
    private const int DeepestSave = 20;

    /// <summary>One with everything in the game has perhaps 50,000. Each takes a hundred bytes of memory and more, however short it is.</summary>
    private const int MostElements = 200_000;

    /// <summary>Null if this is not a save.</summary>
    public static XElement? Read(byte[] content)
    {
        try
        {
            if (IsTooDeepOrMany(content))
            {
                return null;
            }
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

    private static bool IsTooDeepOrMany(byte[] content)
    {
        using var reader = XmlReader.Create(new MemoryStream(content), Strict);
        var elements = 0;
        while (reader.Read())
        {
            elements += reader.NodeType == XmlNodeType.Element ? 1 + reader.AttributeCount : 0;
            if (reader.Depth > DeepestSave || elements > MostElements)
            {
                return true;
            }
        }
        return false;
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

    /// <summary>The heroes that were changed in the editor. The others have version 1, and their looks are in the game.</summary>
    public static IEnumerable<(XElement Hero, uint Id, uint Version)> ChangedHeroes(XElement user) =>
        from hero in user.Elements("creatures").Elements("creature")
        let id = uint.TryParse(hero.Element("id")?.Value, out var number) ? number : 0
        let version = uint.TryParse(hero.Element("version")?.Value, out var number) ? number : 0
        where version > OriginalLook
        select (hero, id, version);

    private const uint OriginalLook = 1;

    /// <param name="number">The look's, or null for the original one.</param>
    public static void SetLook(XElement hero, uint? number)
    {
        hero.SetElementValue("version", number ?? OriginalLook);
        // The server makes these anew for each answer. Those in a file from elsewhere could lead the game anywhere
        hero.SetElementValue("png_large_url", "");
        hero.SetElementValue("png_thumb_url", "");
    }

    /// <summary>Whether something that the host gave or took is in it (docs/hostchanges.md).</summary>
    public static bool HasChange(XElement user, string number) => Changes(user).Contains(number);

    public static IEnumerable<string> Changes(XElement user) => user.Elements("changes").Elements("change").Select(change => change.Value);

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
