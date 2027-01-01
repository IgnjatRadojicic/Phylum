using CommunityToolkit.Mvvm.ComponentModel;
using CommunityToolkit.Mvvm.Input;
using Phylum.Launcher.Application.Guide;
using Phylum.Launcher.Desktop.Services;
using Phylum.Launcher.Desktop.Shell;
using Phylum.Launcher.Domain.Guide;

namespace Phylum.Launcher.Desktop.Guide;

/// <summary>
/// Explains the game, Phylum, the network and what to do about common problems. Our own texts come with the launcher; what
/// belongs to the game is read from the player's copy.
/// </summary>
internal sealed partial class GuideViewModel(IGameBookReader reader, ILinkOpener links) : ObservableObject, IPage
{
    private static readonly NoGameYet Nothing = new();

    private readonly Topic _heroes = new("Heroes", Nothing), _abilities = new("Abilities", Nothing), _enemies = new("Enemies", Nothing),
        _bosses = new("Bosses", Nothing), _captains = new("Captains", Nothing), _maps = new("Maps", Nothing);

    public string Title => "Guide";

    public IReadOnlyList<Section> Sections => field ??=
    [
        new Section("The game",
        [
            Text("How the game plays", "game-start"), _heroes, _abilities, _enemies, _bosses, _captains, _maps, Text("Runs and Endless Mode", "game-run"),
            Text("Objectives and medals", "game-objectives"), Text("Items, crystals and DNA", "game-items"), Text("New items", "game-new-items"), Text("Overdrive", "game-overdrive"),
            Text("Chat commands", "game-commands"), Text("Bots", "game-bots"), Text("Game versions", "game-versions"),
        ]),
        new Section("Phylum", [Text("Phylum", "phylum")]),
        new Section("Network and security", [Text("Network and security", "network"), Text("Public servers", "servers")]),
        new Section("Problems", [new Topic("Problems", new QuestionPage("problems"))]),
        new Section("Developers",
        [
            Text("Start here", "dev-start"), Text("Building Phylum", "dev-build"), Text("Docker", "dev-docker"), Text("Networking", "dev-network"),
            Text("The game and its server", "dev-server"), Text("Encryption and OpenSSL", "dev-encryption"), Text("Playing with friends", "dev-friends"), Text("Public servers", "dev-hosting"),
            Text("Lua 5.1", "dev-lua"), Text("Bytecode", "dev-bytecode"), Text("The game's files", "dev-files"), Text("Reading the program", "dev-program"),
            Text("The launcher", "dev-launcher"), Text("Tests and releases", "dev-testing"), Text("Development commands", "dev-commands"),
        ]),
        new Section("Hall of Fame", [new Topic("Hall of Fame", new HallOfFame("hall-of-fame"))]),
    ];

    [ObservableProperty]
    public partial Section? CurrentSection { get; set; }

    /// <summary>Whenever the page is opened, until there is a game to read from.</summary>
    [RelayCommand]
    private async Task Load()
    {
        CurrentSection ??= Sections[0];
        if (_heroes.Content != Nothing || await reader.ReadAsync() is not { } book)
        {
            return;
        }
        var places = book.Planets.SelectMany(planet => planet.Visits, (planet, visit) => (visit.End, visit.World, Place: $"{visit.Level} {planet.Name}")).OrderBy(end => end.World).ToLookup(end => end.End, end => end.Place);
        var homes = book.Planets.SelectMany(planet => planet.Enemies, (planet, enemy) => (enemy, planet.Name)).ToLookup(home => home.enemy, home => home.Name);
        var genesis = Enum.GetValues<Genesis>().ToDictionary(one => one, one => new Emblem(one.ToString(), book.Emblems.Genesis.GetValueOrDefault(one)));
        var enemies = book.Enemies.ToDictionary(enemy => enemy.Name, enemy => new Entry(enemy.Name, enemy.Genesis is { } one ? genesis[one] : null,
            string.Join(", ", (enemy.Kind == EnemyKind.Common ? homes : places)[enemy.Name].Distinct()), enemy.Details.Count > 0 ? enemy.Details : [enemy.Text], enemy.Picture));
        // Reading a hundred pictures takes a moment
        _heroes.Content = await Task.Run(() => HeroesOf(book, genesis));
        _abilities.Content = AbilitiesOf(book, genesis);
        _enemies.Content = Those(EnemyKind.Common, null);
        _bosses.Content = Those(EnemyKind.Boss, FirstTime);
        _captains.Content = Those(EnemyKind.Captain, FirstTime);
        _maps.Content = MapsOf(book, enemies);

        EntryList Those(EnemyKind kind, string? note) => new([.. book.Enemies.Where(enemy => enemy.Kind == kind).Select(enemy => enemies[enemy.Name])], note);
    }

    private const string FirstTime = "The levels are those of your first time through the campaign. One that you have finished comes on a random planet when you play it again, and its captain comes with the planet.";

    [RelayCommand]
    private async Task Follow(Uri link) => await links.OpenAsync(link);

    private static Topic Text(string title, string file) => new(title, new GuidePage(file));

    private static HeroList HeroesOf(GameBook book, Dictionary<Genesis, Emblem> genesis)
    {
        var classes = Enum.GetValues<HeroClass>().ToDictionary(one => one, one => new Emblem(one.ToString(), book.Emblems.Classes.GetValueOrDefault(one)));
        var values = book.Heroes.Select(hero => hero.Values).ToList();
        var most = new HeroValues(values.Max(v => v.Health), values.Max(v => v.Power), values.Max(v => v.Strength), values.Max(v => v.Dexterity), values.Max(v => v.Mind));
        return new HeroList([.. book.Heroes.GroupBy(hero => hero.Name).Select(group => new HeroCard([.. group], most, genesis[group.First().Genesis], classes[group.First().Class]))]);
    }

    private static EntryList AbilitiesOf(GameBook book, Dictionary<Genesis, Emblem> genesis) => new(
    [
        .. from pair in book.Heroes.SelectMany(hero => hero.Abilities, (hero, ability) => (hero, ability))
           group pair by pair.ability.Name into same
           orderby same.Key
           let ability = same.First().ability
           let owners = ability.Kind == AbilityKind.Variant ? ["One variant of each hero"] : same.Select(pair => pair.hero.Name).Distinct().Append(HeroCard.Describe(ability.Kind))
           select new AbilityEntry(ability, genesis[same.First().hero.Genesis], string.Join(", ", owners)),
    ]);

    private static EntryList MapsOf(GameBook book, Dictionary<string, Entry> enemies) => new(
    [
        .. book.Planets.Select(planet => new MapCard(planet.Name,
            [.. planet.Visits.Select(visit => new Stop(visit.Level, enemies.GetValueOrDefault(visit.End) ?? new Entry(visit.End, null, "", []), visit.IsBoss))],
            [.. planet.Enemies.Select(name => enemies.GetValueOrDefault(name)).OfType<Entry>()])),
    ], FirstTime);
}
