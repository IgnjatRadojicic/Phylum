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

internal sealed class GuidePage(string file)
{
    public IReadOnlyList<GuideBlock> Blocks => field ??= GuideText.Load(file);
}

/// <summary>Stands in for what comes out of the game, until there is one.</summary>
internal sealed class NoGameYet;

/// <summary>A long list to search in, such as the enemies.</summary>
internal sealed partial class EntryList(IReadOnlyList<Entry> entries, string? note = null) : ObservableObject
{
    /// <summary>What has to be known about the whole list.</summary>
    public string? Note => note;

    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(Found))]
    [NotifyPropertyChangedFor(nameof(Count))]
    public partial string Search { get; set; } = "";

    public IReadOnlyList<Entry> Found => [.. entries.Where(entry => entry.Has(Search.Trim()))];

    public string Count => string.Create(CultureInfo.InvariantCulture, $"{Found.Count} of {entries.Count}");
}

/// <param name="Side">In quiet letters beside the title, such as where an enemy lives.</param>
internal sealed record Entry(string Title, string Side, string Text)
{
    public bool HasText => Text.Length > 0;

    public bool Has(string search) => search.Length == 0 || new[] { Title, Side, Text }.Any(text => text.Contains(search, StringComparison.OrdinalIgnoreCase));
}

internal sealed partial class HeroList(IReadOnlyList<HeroGroup> heroes) : ObservableObject
{
    public const string All = "All types";

    public IReadOnlyList<string> Kinds { get; } = [All, .. Enum.GetNames<Genesis>().Order(StringComparer.Ordinal)];

    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(Found))]
    public partial string Kind { get; set; } = All;

    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(Found))]
    public partial string Search { get; set; } = "";

    /// <summary>Null while the player looks at all of them.</summary>
    [ObservableProperty]
    public partial HeroGroup? Selected { get; set; }

    public IReadOnlyList<HeroGroup> Found => [.. heroes.Where(hero => (Kind == All || hero.Kind == Kind) && hero.Name.Contains(Search.Trim(), StringComparison.OrdinalIgnoreCase))];

    [RelayCommand]
    private void Open(HeroGroup hero) => Selected = hero;

    [RelayCommand]
    private void Back() => Selected = null;
}

/// <summary>The four variants of a hero, which share all but one ability and some values.</summary>
internal sealed class HeroGroup(IReadOnlyList<Hero> variants)
{
    private readonly Hero _first = variants[0];

    public string Name => _first.Name;

    public string Title => _first.Title;

    public string Kind => _first.Genesis.ToString();

    public string Description => $"{_first.Genesis} {_first.Class}";

    public string Story => _first.Story;

    public Bitmap? Image => Variants[0].Image;

    public IReadOnlyList<Entry> Abilities { get; } =
        [.. variants[0].Abilities.Where(ability => ability.Kind != AbilityKind.Variant).Select(ability => new Entry(ability.Name, Describe(ability.Kind), ability.Text))];

    public IReadOnlyList<HeroVariant> Variants => field ??= [.. variants.Select(hero => new HeroVariant(hero))];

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

internal sealed class HeroVariant(Hero hero)
{
    private readonly Ability _ability = hero.Abilities.Single(ability => ability.Kind == AbilityKind.Variant);

    public Bitmap? Image { get; } = hero.PicturePath is { } path ? new Bitmap(path) : null;

    public string Ability => _ability.Name;

    public string Text => _ability.Text;

    public string Values { get; } = string.Create(CultureInfo.InvariantCulture,
        $"Strength {hero.Values.Strength}, dexterity {hero.Values.Dexterity}, mind {hero.Values.Mind}, health {hero.Values.Health}, power {hero.Values.Power}");

    public string Unlock { get; } = string.Create(CultureInfo.InvariantCulture, $"From player level {hero.UnlockLevel}");
}
