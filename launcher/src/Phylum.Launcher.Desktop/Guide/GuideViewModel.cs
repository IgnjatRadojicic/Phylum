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
            Text("Objectives and medals", "game-objectives"), Text("Items, crystals and DNA", "game-items"), Text("Overdrive", "game-overdrive"),
        ]),
        new Section("Phylum", [Text("Phylum", "phylum")]),
        new Section("Network and security", [Text("Network and security", "network")]),
        new Section("Problems", [Text("Problems", "problems")]),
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
        _heroes.Content = new HeroList([.. book.Heroes.GroupBy(hero => hero.Name).Select(group => new HeroGroup([.. group]))]);
        _abilities.Content = AbilitiesOf(book);
        _enemies.Content = EnemiesOf(book, EnemyKind.Common, homes);
        _bosses.Content = EnemiesOf(book, EnemyKind.Boss, places);
        _captains.Content = EnemiesOf(book, EnemyKind.Captain, places);
        _maps.Content = MapsOf(book);
    }

    [RelayCommand]
    private async Task Follow(Uri link) => await links.OpenAsync(link);

    private static Topic Text(string title, string file) => new(title, new GuidePage(file));

    private static EntryList AbilitiesOf(GameBook book) => new(
    [
        .. from pair in book.Heroes.SelectMany(hero => hero.Abilities, (hero, ability) => (hero, ability))
           group pair by pair.ability.Name into same
           orderby same.Key
           let ability = same.First().ability
           select new Entry(same.Key, SideOf([.. same.Select(pair => pair.hero)], ability.Kind), ability.Text),
    ]);

    private static EntryList MapsOf(GameBook book) => new([.. book.Planets.Select(planet => new Entry(planet.Name, string.Join(", ", planet.Visits.Select(visit => visit.Level)),
        string.Join('\n', planet.Visits.Select(visit => $"{visit.Level} ends with {visit.End}{(visit.IsBoss ? ", the boss of this planet" : "")}."))))], FirstTime);

    /// <param name="places">Where each of them can be met.</param>
    private static EntryList EnemiesOf(GameBook book, EnemyKind kind, ILookup<string, string> places) => new(
    [
        .. from enemy in book.Enemies
           where enemy.Kind == kind
           let side = places[enemy.Name].Distinct().Prepend(enemy.Genesis?.ToString() ?? "").Where(text => text.Length > 0)
           select new Entry(enemy.Name, string.Join(", ", side), string.Join('\n', enemy.Details.Count > 0 ? enemy.Details : [enemy.Text])),
    ], kind == EnemyKind.Common ? null : FirstTime);

    private const string FirstTime = "The levels are those of your first time through the campaign. One that you have finished comes on a random planet when you play it again, and its captain comes with the planet.";

    /// <summary>Whose ability it is: one hero's, or one that a whole type shares.</summary>
    private static string SideOf(IReadOnlyList<Hero> heroes, AbilityKind kind) => kind == AbilityKind.Variant
        ? $"{heroes[0].Genesis}, one variant of each hero"
        : $"{string.Join(", ", heroes.Select(hero => hero.Name).Distinct())}, {HeroGroup.Describe(kind).ToLowerInvariant()}";
}
