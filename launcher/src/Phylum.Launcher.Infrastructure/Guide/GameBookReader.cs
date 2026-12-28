using System.Globalization;
using System.Text.RegularExpressions;
using System.Xml.Linq;
using AssetData.Parser;
using Phylum.Launcher.Application.Games;
using Phylum.Launcher.Application.Guide;
using Phylum.Launcher.Domain.Games;
using Phylum.Launcher.Domain.Guide;
using Phylum.Launcher.Infrastructure.GameData;

namespace Phylum.Launcher.Infrastructure.Guide;

/// <summary>
/// Puts the guide's part about the game together, from what the setup has unpacked for the server and from the game's
/// texts. Read when it is wanted and kept nowhere, so nothing of the game lies in one more place.
/// </summary>
internal sealed partial class GameBookReader(LauncherFolders folders, GameService games) : IGameBookReader
{
    private const int LevelsPerWorld = 4;

    /// <summary>The hash of a table whose name nobody has found. It holds "Floating Isles" and the others.</summary>
    private const uint PlanetNames = 0xD28E4282;

    private const uint EmblemGroup = 0x011C0C59;

    /// <summary>The others are called like "icon_plasma". The name of this one is not known.</summary>
    private const uint QuantumEmblem = 0xE54432EC;

    private static readonly string[] EnemyLists = ["minion", "special"];

    public async Task<GameBook?> ReadAsync(CancellationToken cancellation)
    {
        if (await games.GetAsync(cancellation) is not { } game || !Directory.Exists(Path.Combine(folders.ServerData, "playerclass")))
        {
            return null;
        }
        return await Task.Run(() =>
        {
            var texts = new GameTexts(game);
            using var pictures = new InterfacePictures(game);
            return new GameBook(ReadHeroes(texts, new AbilityTexts(folders, texts, pictures), cancellation), ReadEnemies(game), ReadPlanets(texts, cancellation), ReadEmblems(pictures));
        }, cancellation);
    }

    private static Emblems ReadEmblems(InterfacePictures pictures)
    {
        return new Emblems(
            Find(Enum.GetValues<Genesis>(), genesis => genesis == Genesis.Quantum ? QuantumEmblem : DbpfReader.FnvHash($"icon_{genesis}")),
            Find(Enum.GetValues<HeroClass>(), hero => DbpfReader.FnvHash($"icon_{hero}")));

        Dictionary<T, ReadOnlyMemory<byte>> Find<T>(IEnumerable<T> all, Func<T, uint> name) where T : notnull =>
            all.Select(one => (one, picture: pictures.Find(EmblemGroup, name(one)))).Where(found => found.picture is not null).ToDictionary(found => found.one, found => new ReadOnlyMemory<byte>(found.picture));
    }

    // The game has a few heroes for its own tests as well. The real ones all start like this
    private List<Hero> ReadHeroes(GameTexts texts, AbilityTexts abilities, CancellationToken cancellation)
    {
        var heroes = new List<Hero>();
        foreach (var path in Directory.EnumerateFiles(Path.Combine(folders.ServerData, "playerclass"), "PC_*.playerClass.xml"))
        {
            cancellation.ThrowIfCancellationRequested();
            var id = Path.GetFileName(path).Split('.')[0];
            var hero = XElement.Load(path);
            var table = Text(hero, "localeTableID");
            var name = texts.Find(table, IdIn(hero, "shortNameLocaleKey"));
            if (name is null || Asset("classattributes", Text(hero, "mpClassAttributes"), "ClassAttributes") is not { } values)
            {
                continue;
            }
            var picture = Path.Combine(folders.Server, "data", "www", "static", "template_png", FormattableString.Invariant($"{DbpfReader.FnvHash(id + ".Noun")}_thumb.png"));
            heroes.Add(new Hero(id, name, texts.Find(table, IdIn(hero, "nameLocaleKey")) ?? name,
                Variant().Match(id) is { Success: true } variant ? variant.Groups[1].Value[0] - '0' : 0,
                (Genesis)Whole(hero, "creatureType"), (HeroClass)Whole(hero, "creatureClass"), Whole(hero, "unlockLevel"),
                Plain(texts.Find(table, StoryId) ?? "", name),
                new HeroValues(Whole(values, "baseHealth"), Whole(values, "baseMana"), Whole(values, "baseStrength"), Whole(values, "baseDexterity"), Whole(values, "baseMind")),
                [.. AbilityFields.Select(field => abilities.Find(field.Kind, Text(hero, field.Name), table) is { } found ? found with { Text = Plain(found.Text, name) } : null).OfType<Ability>()],
                File.Exists(picture) ? picture : null));
        }
        return [.. heroes.OrderBy(hero => hero.Name, StringComparer.Ordinal).ThenBy(hero => hero.Variant)];
    }

    /// <summary>The same number in every hero's table.</summary>
    private const uint StoryId = 0x0ACAF252;

    /// <summary>The names of the fields are one off, since the installer that named them did not know the first.</summary>
    private static readonly (string Name, AbilityKind Kind)[] AbilityFields =
    [
        ("specialAbility1", AbilityKind.Basic), ("specialAbility2", AbilityKind.Own), ("specialAbility3", AbilityKind.Variant),
        ("passiveAbility", AbilityKind.Squad), ("sharedAbilityOffset", AbilityKind.Passive),
    ];

    private List<Enemy> ReadEnemies(GameInstallation game)
    {
        using var pictures = new CreaturePictures(game);
        var enemies = new Dictionary<string, Enemy>();
        foreach (var path in Directory.EnumerateFiles(Path.Combine(folders.ServerData, "nonplayerclass")).Order(StringComparer.Ordinal))
        {
            // The noun of a creature is called like its class. What the game has no picture of is a helper of some script
            if (EnemyIn(XElement.Load(path)) is { } enemy && !enemies.ContainsKey(enemy.Name)
                && Asset("noun", Path.GetFileName(path), "Noun") is { } noun && pictures.Read(HexIn(noun, "assetId")) is { } picture)
            {
                enemies.Add(enemy.Name, enemy with { Picture = picture });
            }
        }
        // The last boss comes back stronger in the later rounds, with a number behind the name
        return [.. enemies.Values.Where(enemy => enemy.Kind != EnemyKind.Boss || !enemies.ContainsKey(enemy.Name.TrimEnd('I', ' ')) || !enemy.Name.EndsWith('I')).OrderBy(enemy => enemy.Name, StringComparer.Ordinal)];
    }

    /// <summary>Null for doors, plants and the like, and for what the game's makers left out themselves.</summary>
    private static Enemy? EnemyIn(XElement npc)
    {
        EnemyKind? kind = Whole(npc, "mNPCType") switch
        {
            0 or 1 or 5 => EnemyKind.Common,
            2 => EnemyKind.Boss,
            7 => EnemyKind.Captain,
            _ => null,
        };
        var name = Text(npc.Element("name"), "text");
        var genesis = Whole(npc, "creatureType");
        return kind is null || name.Length == 0 || name.Contains("(Not Used)", StringComparison.Ordinal) ? null
            : new Enemy(name, kind.Value, genesis <= (int)Genesis.Necro ? (Genesis)genesis : null, Text(npc.Element("description"), "text"),
                [.. (npc.Element("longDescription")?.Elements("entry") ?? []).Select(entry => Text(entry.Element("description"), "text")).Where(text => text.Length > 0)], default);
    }

    private List<Planet> ReadPlanets(GameTexts texts, CancellationToken cancellation)
    {
        var chain = XElement.Load(Path.Combine(folders.ServerData, "chainlevels", "ChainLevels.ChainLevels.xml"));
        var planets = new Dictionary<string, (string Name, XElement Level, List<Visit> Visits)>();
        var number = 0;
        foreach (var file in chain.Descendants("entry").Select(entry => Text(entry, "unk1")).Where(name => name.Length > 0))
        {
            cancellation.ThrowIfCancellationRequested();
            var index = number++;
            if (!planets.TryGetValue(file, out var planet))
            {
                if (Asset("level", file, "Level") is not { } level)
                {
                    continue;
                }
                planets[file] = planet = (texts.Find(PlanetNames, (uint)Whole(level, "name")) ?? file.Split('.')[0], level, []);
            }
            var isBoss = index % LevelsPerWorld == LevelsPerWorld - 1;
            var ends = isBoss ? Asset("levelconfig", Text(planet.Level, "planetConfig"), "LevelConfig")?.Element("boss") : planet.Level.Element("levelConfig")?.Element("captain");
            // Some first entries lead to a noun that is not in the game. A boss has the same name every time
            var end = (ends?.Elements("entry") ?? []).Where(entry => isBoss || (Whole(entry, "minDifficulty") <= number && number <= Whole(entry, "maxDifficulty")))
                .Select(NameOf).OfType<string>().FirstOrDefault();
            var world = index / LevelsPerWorld + 1;
            planet.Visits.Add(new Visit(world, $"{world}-{index % LevelsPerWorld + 1}", end ?? "", isBoss));
        }
        return [.. planets.Values.Select(planet => new Planet(planet.Name, planet.Visits,
            [.. EnemyLists.SelectMany(kind => planet.Level.Element("levelConfig")?.Element(kind)?.Elements("entry") ?? []).Select(NameOf).OfType<string>().Distinct()]))];
    }

    /// <summary>From an entry in a level's list to the noun, and from there to the class, which has the name.</summary>
    private string? NameOf(XElement? entry) =>
        entry is not null && Asset("noun", Text(entry, "mpNoun"), "Noun")?.Descendants("npcClassData").FirstOrDefault() is { } reference
        && Asset("nonplayerclass", reference.Value.Trim(), "NonPlayerClass") is { } npc && Text(npc.Element("name"), "text") is { Length: > 0 } name ? name : null;

    /// <summary>The files of a folder by their name. The game itself does not care about capitals.</summary>
    private readonly Dictionary<string, Dictionary<string, string>> _files = [];

    /// <summary>Some names are known to the game only as their hash, and so the file is called after that.</summary>
    private XElement? Asset(string folder, string name, string kind)
    {
        if (!_files.TryGetValue(folder, out var files))
        {
            _files[folder] = files = Directory.EnumerateFiles(Path.Combine(folders.ServerData, folder)).ToDictionary(path => Path.GetFileName(path), StringComparer.OrdinalIgnoreCase);
        }
        var bare = name.Split('.')[0];
        return (files.GetValueOrDefault($"{bare}.{kind}.xml") ?? files.GetValueOrDefault($"0x{DbpfReader.FnvHash(bare):X8}.{kind}.xml")) is { } path ? XElement.Load(path) : null;
    }

    private static string Text(XElement? parent, string name) => parent?.Element(name)?.Value.Trim() ?? "";

    private static int Whole(XElement parent, string name) =>
        double.TryParse(Text(parent, name), NumberStyles.Float, CultureInfo.InvariantCulture, out var value) ? (int)value : 0;

    private static uint IdIn(XElement parent, string name) => Text(parent, name).Split('!') is [_, var id] ? Hex(id) : 0;

    private static uint HexIn(XElement parent, string name) => Hex(Text(parent, name));

    private static uint Hex(string text) => text.StartsWith("0x", StringComparison.OrdinalIgnoreCase)
        && uint.TryParse(text[2..], NumberStyles.HexNumber, CultureInfo.InvariantCulture, out var value) ? value : 0;

    /// <summary>The game fills in names and numbers itself. A number depends on the hero's items, so we cannot tell it.</summary>
    private static string Plain(string text, string hero)
    {
        text = text.Replace("~br~", "\n", StringComparison.Ordinal).Replace("~CHAR_NAME~", hero, StringComparison.Ordinal);
        return Placeholder().Replace(NumberWithUnit().Replace(text, ""), "several");
    }

    [GeneratedRegex(@"_v(\d)$")]
    private static partial Regex Variant();

    /// <summary>"up to ~damage~ energy damage", "~min~-~max~ physical damage" and "a ~radius~m cone" read well without.</summary>
    [GeneratedRegex(@"(?:up to )?~[A-Za-z]+~(?:-~[A-Za-z]+~)? (?=\w+ damage)|~[A-Za-z]+~m ")]
    private static partial Regex NumberWithUnit();

    [GeneratedRegex("~[A-Za-z]+~")]
    private static partial Regex Placeholder();
}
