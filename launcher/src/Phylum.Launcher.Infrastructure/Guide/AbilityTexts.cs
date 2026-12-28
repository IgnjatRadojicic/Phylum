using System.Globalization;
using AssetData.Parser;
using Phylum.Launcher.Domain.Guide;
using Phylum.Launcher.Infrastructure.GameData;

namespace Phylum.Launcher.Infrastructure.Guide;

/// <summary>Finds the script of an ability, and through it the ability's texts.</summary>
internal sealed class AbilityTexts
{
    private static readonly string[] Folders = ["Abilities", "Modifiers"];

    private const uint IconGroup = 0x099DFB88;  // The largest of three, with 40 x 40 pixels

    private readonly GameTexts _texts;
    private readonly InterfacePictures _pictures;

    /// <summary>By every name that a script mentions, its own among them.</summary>
    private readonly ILookup<string, Script> _scripts;

    public AbilityTexts(LauncherFolders folders, GameTexts texts, InterfacePictures pictures)
    {
        (_texts, _pictures) = (texts, pictures);
        var scripts =
            from folder in Folders
            from path in Directory.EnumerateFiles(Path.Combine(folders.ServerData, folder), "*.lua")
            let constants = ScriptConstants.Read(File.ReadAllBytes(path))
            where constants.Contains("localizedName")
            select new Script(folder == "Modifiers", Bare(Path.GetFileNameWithoutExtension(path)), constants);
        _scripts = scripts.SelectMany(script => script.Constants.Distinct(), (script, name) => (script, name)).ToLookup(pair => pair.name, pair => pair.script);
    }

    /// <summary>Null if the game has no name for it.</summary>
    public Ability? Find(AbilityKind kind, string ability, string heroTable)
    {
        // Others mention it too, such as one that makes it stronger
        var script = _scripts[ability].OrderByDescending(script => script.File == Bare(ability))
            .ThenByDescending(script => script.Constants.Contains("nAbility_" + ability) || script.Constants.Contains("nModifier_" + ability))
            .ThenByDescending(script => script.IsModifier == (kind == AbilityKind.Passive)).FirstOrDefault();
        if (script is null)
        {
            return null;
        }
        var tables = new[] { heroTable, After(script, "localizedGroup"), "LabsAbilities" }.OfType<string>().Distinct().ToArray();
        var ids = script.Constants.Select(IdIn).OfType<uint>().ToList();
        // A few scripts keep the numbers of their texts at the top, the name first
        var name = Find(IdAfter(script, "localizedName") ?? ids.FirstOrDefault());
        var text = Find(ids.FirstOrDefault(id => id >> 16 == ShortTexts)) ?? Find(IdAfter(script, "localizedDescription") ?? 0);
        return name is null ? null : new Ability(kind, name, text ?? "", IconOf(script));

        string? Find(uint id) => tables.Select(table => _texts.Find(table, id)).OfType<string>().FirstOrDefault();
    }

    /// <summary>
    /// A script says <c>icon = nUtil.SPID("blinkStrike")</c>. A few name the icon before that, and then it is the first of
    /// their words that an icon is called by.
    /// </summary>
    private byte[]? IconOf(Script script) => script.Constants.SkipWhile(constant => constant != "icon").Skip(1).Take(3).Concat(script.Constants)
        .Select(name => _pictures.Find(IconGroup, DbpfReader.FnvHash(name))).OfType<byte[]>().FirstOrDefault();

    /// <summary>The numbers of all texts that tell about an ability without its numbers begin like this.</summary>
    private const uint ShortTexts = 0x0BB4;

    private static uint? IdAfter(Script script, string key) => script.Constants.SkipWhile(constant => constant != key).Skip(1).Take(2).Select(IdIn).OfType<uint>().Cast<uint?>().FirstOrDefault();

    private static uint? IdIn(string constant) => constant.StartsWith("0x", StringComparison.OrdinalIgnoreCase)
        && uint.TryParse(constant[2..].Trim(), NumberStyles.HexNumber, CultureInfo.InvariantCulture, out var id) ? id : null;

    private static string? After(Script script, string key) => script.Constants.SkipWhile(constant => constant != key).Skip(1).FirstOrDefault();

    private static string Bare(string name)
    {
        name = name.Replace("_", "", StringComparison.Ordinal).ToUpperInvariant();
        return name.StartsWith("ABILITY", StringComparison.Ordinal) ? name["ABILITY".Length..] : name.StartsWith("MODIFIER", StringComparison.Ordinal) ? name["MODIFIER".Length..] : name;
    }

    private sealed record Script(bool IsModifier, string File, IReadOnlyList<string> Constants);
}
