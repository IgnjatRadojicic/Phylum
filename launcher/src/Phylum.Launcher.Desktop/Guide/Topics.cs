using System.Globalization;
using Avalonia.Media.Imaging;
using CommunityToolkit.Mvvm.ComponentModel;
using CommunityToolkit.Mvvm.Input;
using Phylum.Launcher.Domain.Guide;

namespace Phylum.Launcher.Desktop.Guide;

/// <summary>One entry of the drop-down.</summary>
internal sealed partial class Topic(string title, object content) : ObservableObject
{
    public string Title => title;

    /// <summary>What is shown for it: one of the classes below.</summary>
    [ObservableProperty]
    public partial object Content { get; set; } = content;
}

/// <param name="topics">With more than one, the player chooses from a drop-down.</param>
internal sealed class Section(string title, IReadOnlyList<Topic> topics) : ObservableObject
{
    public string Title => title;

    public IReadOnlyList<Topic> Topics => topics;

    public bool HasChoice => topics.Count > 1;

    /// <summary>Never null, although the drop-down says so for a moment while it is taken off the page.</summary>
    public Topic? Current
    {
        get;
        set
        {
            if (value is not null)
            {
                SetProperty(ref field, value);
            }
        }
    } = topics[0];
}

/// <summary>One of our own texts.</summary>
internal sealed class GuidePage(string file)
{
    public IReadOnlyList<GuidePart> Parts => field ??= GuideText.Load(file);
}

/// <summary>Our own text as well, but each part is a question that opens with a click.</summary>
internal sealed class QuestionPage(string file)
{
    public IReadOnlyList<GuidePart> Parts => field ??= GuideText.Load(file);
}

/// <summary>Those who built ReCap. The first part of the text introduces them, the last one thanks the others, and each one between is a person.</summary>
internal sealed class HallOfFame(string file)
{
    private IReadOnlyList<GuidePart> Parts => field ??= GuideText.Load(file);

    public GuidePart Introduction => Parts[0];

    public IReadOnlyList<GuidePart> People => [.. Parts.Skip(1).SkipLast(1)];

    public string ThanksTitle => Parts[^1].Title;

    public IReadOnlyList<GuideBlock> Names => [.. Parts[^1].Blocks.OfType<Point>()];

    public IReadOnlyList<GuideBlock> Thanks => [.. Parts[^1].Blocks.Where(block => block is not Point)];
}

/// <summary>Stands in for what comes out of the game, until there is one.</summary>
internal sealed class NoGameYet;

/// <summary>A genesis or a class, with the game's own sign for it.</summary>
internal sealed class Emblem(string name, ReadOnlyMemory<byte> picture)
{
    public string Name => name;

    public Bitmap? Image { get; } = picture.IsEmpty ? null : new Bitmap(new MemoryStream(picture.ToArray()));
}

/// <summary>Something in a list that can be searched and sorted by genesis.</summary>
internal abstract class Card(Emblem? genesis, ReadOnlyMemory<byte> picture) : ObservableObject
{
    /// <summary>Null for none.</summary>
    public Emblem? Genesis => genesis;

    public Bitmap? Image => field ??= picture.IsEmpty ? null : new Bitmap(new MemoryStream(picture.ToArray()));

    public bool HasImage => !picture.IsEmpty;

    /// <summary>All that a search looks at.</summary>
    protected abstract IEnumerable<string> Words { get; }

    public bool Has(string search) => search.Length == 0 || Words.Any(word => word.Contains(search, StringComparison.OrdinalIgnoreCase));
}

/// <param name="side">Beside the genesis, such as where an enemy lives.</param>
internal class Entry(string title, Emblem? genesis, string side, IReadOnlyList<string> lines, ReadOnlyMemory<byte> picture = default) : Card(genesis, picture)
{
    public string Title => title;

    public string Side => side;

    public IReadOnlyList<string> Lines => lines;

    protected override IEnumerable<string> Words => [title, side, .. lines];
}

/// <summary>Its picture is a small icon, and not a creature.</summary>
internal sealed class AbilityEntry(Ability ability, Emblem? genesis, string side) : Entry(ability.Name, genesis, side, [ability.Text], ability.Icon);

/// <summary>A planet, with who waits at the end of each visit.</summary>
internal sealed class MapCard(string title, IReadOnlyList<Stop> stops, IReadOnlyList<Entry> enemies) : Card(null, default)
{
    public string Title => title;

    public IReadOnlyList<Stop> Stops => stops;

    public IReadOnlyList<Entry> Enemies => enemies;

    protected override IEnumerable<string> Words => [title, .. stops.SelectMany(stop => new[] { stop.Level, stop.End.Title }), .. enemies.Select(enemy => enemy.Title)];
}

internal sealed record Stop(string Level, Entry End, bool IsBoss);

internal abstract partial class CardList : ObservableObject
{
    private static readonly Emblem All = new("All", default);

    private readonly IReadOnlyList<Card> _cards;

    protected CardList(IReadOnlyList<Card> cards, string? note)
    {
        (_cards, Note) = (cards, note);
        var found = cards.Select(card => card.Genesis).OfType<Emblem>().Distinct().ToList();
        Kinds = found.Count > 1 ? [All, .. found.OrderBy(kind => kind.Name, StringComparer.Ordinal)] : [];
        Kind = First;
    }

    /// <summary>What has to be known about the whole list.</summary>
    public string? Note { get; }

    /// <summary>Only what the list really has. Empty if there is nothing to choose from.</summary>
    public IReadOnlyList<Emblem> Kinds { get; }

    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(Found))]
    [NotifyPropertyChangedFor(nameof(Count))]
    public partial Emblem? Kind { get; set; }

    /// <summary>The page lets go of the choice when it is left.</summary>
    partial void OnKindChanged(Emblem? value) => Kind ??= First;

    private Emblem? First => Kinds.Count > 0 ? Kinds[0] : null;

    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(Found))]
    [NotifyPropertyChangedFor(nameof(Count))]
    public partial string Search { get; set; } = "";

    public IReadOnlyList<Card> Found => [.. _cards.Where(card => (Kind is null || Kind == All || card.Genesis == Kind) && card.Has(Search.Trim()))];

    public string Count => string.Create(CultureInfo.InvariantCulture, $"{Found.Count} of {_cards.Count}");
}

/// <summary>A long list, such as the enemies.</summary>
internal sealed class EntryList(IReadOnlyList<Card> entries, string? note = null) : CardList(entries, note);

internal sealed partial class HeroList(IReadOnlyList<HeroCard> heroes) : CardList(heroes, null)
{
    /// <summary>Null while the player looks at all of them.</summary>
    [ObservableProperty]
    public partial HeroCard? Selected { get; set; }

    [RelayCommand]
    private void Open(HeroCard hero) => Selected = hero;

    [RelayCommand]
    private void Back() => Selected = null;
}

/// <summary>The four variants of a hero, which share all but one ability and some values.</summary>
internal sealed partial class HeroCard : Card
{
    private readonly Hero _first;

    /// <param name="most">The highest of each value that any hero has.</param>
    public HeroCard(IReadOnlyList<Hero> variants, HeroValues most, Emblem genesis, Emblem heroClass)
        : base(genesis, variants[0].PicturePath is { } path ? File.ReadAllBytes(path) : ReadOnlyMemory<byte>.Empty)
    {
        (_first, Class) = (variants[0], heroClass);
        Abilities = [.. _first.Abilities.Where(ability => ability.Kind != AbilityKind.Variant).Select(ability => new AbilityEntry(ability, null, Describe(ability.Kind)))];
        Variants = [.. variants.Select(hero => new HeroVariant(hero, most))];
        Variant = Variants[0];
    }

    public string Name => _first.Name;

    public string Title => _first.Title;

    public Emblem Class { get; }

    public string Story => _first.Story;

    public IReadOnlyList<Entry> Abilities { get; }

    public IReadOnlyList<HeroVariant> Variants { get; }

    /// <summary>The one whose values are shown.</summary>
    [ObservableProperty]
    public partial HeroVariant? Variant { get; set; }

    protected override IEnumerable<string> Words => [Name, Class.Name, .. _first.Abilities.Select(ability => ability.Name), .. Variants.Select(variant => variant.Ability.Title)];

    public static string Describe(AbilityKind kind) => kind switch
    {
        AbilityKind.Basic => "Basic attack",
        AbilityKind.Own => "Ability",
        AbilityKind.Variant => "Ability of this variant",
        AbilityKind.Squad => "Squad ability",
        AbilityKind.Passive => "Passive",
        _ => throw new ArgumentOutOfRangeException(nameof(kind), kind, null),
    };
}

internal sealed class HeroVariant(Hero hero, HeroValues most)
{
    public Bitmap? Image { get; } = hero.PicturePath is { } path ? new Bitmap(path) : null;

    public Entry Ability { get; } = hero.Abilities.Where(ability => ability.Kind == AbilityKind.Variant)
        .Select(ability => new AbilityEntry(ability, null, HeroCard.Describe(ability.Kind))).First();

    public IReadOnlyList<Bar> Values { get; } =
    [
        new("Health", hero.Values.Health, most.Health), new("Power", hero.Values.Power, most.Power), new("Strength", hero.Values.Strength, most.Strength),
        new("Dexterity", hero.Values.Dexterity, most.Dexterity), new("Mind", hero.Values.Mind, most.Mind),
    ];

    public string Unlock { get; } = string.Create(CultureInfo.InvariantCulture, $"Can be chosen from player level {hero.UnlockLevel}");
}

internal sealed record Bar(string Name, int Value, int Most);
