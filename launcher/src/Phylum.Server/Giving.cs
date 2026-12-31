using System.Globalization;
using Phylum.Fleets;
using Phylum.Launcher.Application.Friends;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Infrastructure.GameData;
using Phylum.Server.Accounts;

namespace Phylum.Server;

/// <summary>The orders "unlock", "lock", "grant", "take" and "withdraw". Only for an admin.</summary>
internal sealed class Giving(AccountAdmin accounts, ChangeBook book, SaveVault vault, Catalogue catalogue)
{
    public const string HelpGrant = "What? Such as: grant Silver Gecko, pick. Or: grant Silver Gecko, item 268 30 rare. Or a unique one by its name: grant Silver Gecko, named 10270 40 rare. The panel shows the numbers.";
    public const string HelpTake = "What? Such as: take Silver Gecko, item 12. The panel shows the numbers of their items.";
    public const string HelpHero = "Which hero? Such as: unlock Silver Gecko, Blitz Alpha.";

    private const string NoCatalogue = "This server does not know the names of heroes and items yet. Bring the game's data once more: docs/hosting.md, \"Every day\".";

    private const string AfterSignIn = "Their game shows it after the next sign-in.";

    /// <summary>As people write them. A unique item is basic or uncommon, rare or epic as well.</summary>
    private static readonly string[] Rarities = ["basic", "uncommon", "rare", "epic"];

    /// <summary>Less than whoever gives the order waits. It goes on all the same.</summary>
    internal static readonly TimeSpan Patience = TimeSpan.FromSeconds(3);

    /// <param name="wanted">Such as "Blitz Alpha".</param>
    public async Task<string> UnlockAsync(IOpenDoor door, string name, string wanted, Giver by, CancellationToken cancellation)
    {
        if (await accounts.SaveOfAsync(name, cancellation) is not { } save)
        {
            return Unknown(name);
        }
        if (await catalogue.GetAsync(cancellation) is not { } known)
        {
            return NoCatalogue;
        }
        if (HeroIn(known, wanted) is not { } hero)
        {
            return $"There is no hero called {wanted}. All of them are Alpha, Beta, Gamma or Delta, such as Blitz Alpha.";
        }
        return (await vault.BelongingsAsync(save))?.Heroes.Any(one => one.Name == hero.Name) == true ? $"{name} has {hero.Name} already."
            : await AskAsync(door, name, new Wish(ChangeKind.GiveHero, hero.Name, $"An admin unlocked {hero.Name} for you. You see the hero after your next sign-in.",
                $"{hero.Name} is unlocked for {name}", AfterSignIn, hero.Noun), by, cancellation);
    }

    /// <inheritdoc cref="UnlockAsync"/>
    public async Task<string> LockAsync(IOpenDoor door, string name, string wanted, Giver by, CancellationToken cancellation)
    {
        if (await accounts.SaveOfAsync(name, cancellation) is not { } save)
        {
            return Unknown(name);
        }
        if (await catalogue.GetAsync(cancellation) is not { } known)
        {
            return NoCatalogue;
        }
        var owned = await vault.BelongingsAsync(save);
        if (HeroIn(known, wanted) is not { } hero || owned?.Heroes.Any(one => one.Name == hero.Name) != true)
        {
            return $"{name} has no hero called {wanted}.";
        }
        return owned.Heroes.Count < 2 ? $"{hero.Name} is the only hero of {name}."
            : await AskAsync(door, name, new Wish(ChangeKind.TakeHero, hero.Name, $"An admin locked {hero.Name}. The items are in your bag. You may see the hero until your next sign-in.",
                $"{hero.Name} is locked for {name}", AfterSignIn, hero.Noun), by, cancellation);
    }

    public async Task<string> GrantAsync(IOpenDoor door, string name, IReadOnlyList<string> what, Giver by, CancellationToken cancellation)
    {
        if (await accounts.SaveOfAsync(name, cancellation) is null)
        {
            return Unknown(name);
        }
        if (what is ["pick"])
        {
            return await AskAsync(door, name, new Wish(ChangeKind.GiveHeroPick, "a hero pick", "An admin granted you a hero pick: you can activate one more hero.", $"{name} gets a hero pick",
                "Their game shows it after a level or the next sign-in."), by, cancellation);
        }
        if (what is ["named", ..])
        {
            return await GrantNamedAsync(door, name, what, by, cancellation);
        }
        if (what is not ["item", var number, var levelText, var rarityText])
        {
            return HelpGrant;
        }
        if (await catalogue.GetAsync(cancellation) is not { } known)
        {
            return NoCatalogue;
        }
        if (!int.TryParse(number, NumberStyles.None, CultureInfo.InvariantCulture, out var id) || known.Items.FirstOrDefault(one => one.Id == id) is not { } item)
        {
            return $"There is no item with the number {number}.";
        }
        var highest = Math.Min(item.To, SaveCheck.HighestItemLevel);
        if (!int.TryParse(levelText, NumberStyles.None, CultureInfo.InvariantCulture, out var level) || level < item.From || level > highest)
        {
            return item.From > highest ? $"{item.Name} cannot be had in the game." : $"{item.Name} comes with a level from {item.From} to {highest}.";
        }
        var rarity = Array.IndexOf(Rarities, rarityText);
        if (rarity < 0)
        {
            return $"The rarity is one of these: {string.Join(", ", Rarities)}.";
        }
        var called = $"{item.Name} ({(item.IsUnique ? "unique, " : "")}{rarityText}, level {level})";
        return await AskAsync(door, name, new Wish(ChangeKind.GiveItem, called, $"An admin granted you {called}.", $"{name} gets {called}", "", (uint)id, level,
            item.IsUnique ? Math.Max(1, rarity) + 3 : rarity), by, cancellation);
    }

    /// <summary>The game server does not look at the level of the name, because it can be kept from dropping there. So that is checked here.</summary>
    private async Task<string> GrantNamedAsync(IOpenDoor door, string name, IReadOnlyList<string> what, Giver by, CancellationToken cancellation)
    {
        if (what is not [_, var number, var levelText, var rarityText])
        {
            return HelpGrant;
        }
        if (await catalogue.GetAsync(cancellation) is not { Names: { } names })
        {
            return NoCatalogue;
        }
        if (!int.TryParse(number, NumberStyles.None, CultureInfo.InvariantCulture, out var suffix) || names.FirstOrDefault(one => one.Suffix == suffix) is not { } wanted)
        {
            return $"There is no name with the number {number}.";
        }
        if (!int.TryParse(levelText, NumberStyles.None, CultureInfo.InvariantCulture, out var level) || level < wanted.From || level > SaveCheck.HighestItemLevel)
        {
            return $"{wanted.Name} comes with a level from {wanted.From} to {SaveCheck.HighestItemLevel}.";
        }
        const int basic = 0, basicUnique = 3;
        var rarity = Array.IndexOf(Rarities, rarityText);
        if (rarity <= basic)
        {
            return $"The rarity of a unique item is one of these: {string.Join(", ", Rarities[1..])}.";
        }
        var called = $"{wanted.Name} item for {wanted.Hero} (unique, {rarityText}, level {level})";
        return await AskAsync(door, name, new Wish(ChangeKind.GiveNamedItem, called, $"An admin granted you {called}.", $"{name} gets {called}", "", (uint)suffix, level, rarity + basicUnique), by, cancellation);
    }

    public async Task<string> TakeAsync(IOpenDoor door, string name, IReadOnlyList<string> what, Giver by, CancellationToken cancellation)
    {
        if (await accounts.SaveOfAsync(name, cancellation) is not { } save)
        {
            return Unknown(name);
        }
        if (what is not ["item", var number] || !int.TryParse(number, NumberStyles.None, CultureInfo.InvariantCulture, out var id))
        {
            return HelpTake;
        }
        if ((await vault.BelongingsAsync(save))?.Items.FirstOrDefault(one => one.Number == id) is not { } item)
        {
            return $"{name} has no item with the number {number}.";
        }
        if (item.WornBy is not null)
        {
            return $"{item.WornBy} wears it. Only what lies in the bag can be taken.";
        }
        var known = await catalogue.GetAsync(cancellation);
        var first = known?.Names?.FirstOrDefault(one => one.Suffix == item.Suffix) is { } named ? named.Name + " " : "";
        var called = $"{first}{known?.Items.FirstOrDefault(one => one.Id == item.Part)?.Name ?? $"item {item.Part}"} (level {item.Level})";
        return await AskAsync(door, name, new Wish(ChangeKind.TakeItem, called, $"An admin took {called} from you.", $"{called} is taken from {name}", "They may still see it for a while, but cannot use it.", (uint)id), by, cancellation);
    }

    /// <param name="number">As the panel shows it.</param>
    public async Task<string> WithdrawAsync(string name, string number, CancellationToken cancellation) =>
        long.TryParse(number, NumberStyles.None, CultureInfo.InvariantCulture, out var id) && await book.WithdrawAsync(name, id, cancellation) is { } what
            ? $"{what} does not wait for {name} any more. If it was on its way already, the history says so in a moment." : "That does not wait any more.";

    private async Task<string> AskAsync(IOpenDoor door, string name, Wish wish, Giver by, CancellationToken cancellation)
    {
        if (await book.AskAsync(name, new AccountChange(AccountChange.NewNumber(), wish.Kind, wish.What, wish.Level, wish.Rarity, wish.Text), wish.Name, by, cancellation) is not { } id)
        {
            return $"Too much waits for {name} already.";
        }
        // It is written down, and will happen. From here on nobody must hear that it failed, or they would ask for it a second time
        if (await accounts.SaveOfAsync(name, CancellationToken.None) is { } save)
        {
            await Task.WhenAny(vault.CarryOutAsync(save, CancellationToken.None), Task.Delay(Patience, CancellationToken.None));
        }
        return await book.LookAsync(id, CancellationToken.None) switch
        {
            (ChangeState.Done, _) => $"Done: {wish.Says}. {wish.Then}".TrimEnd(),
            (ChangeState.Refused, { } answer) => $"That did not work. {ChangeBook.Tell(answer)}.",
            _ when door.Visitors.Any(visitor => string.Equals(visitor.Name.Value, name, StringComparison.OrdinalIgnoreCase)) => $"{wish.Says} as soon as it is possible, such as after the level that they are in.",
            _ => $"{wish.Says} at the next sign-in.",
        };
    }

    private static string Unknown(string name) => $"Nobody is called {name} here.";

    private static CatalogueHero? HeroIn(GameCatalogue all, string wanted) => all.Heroes.FirstOrDefault(one => one.Name.Equals(wanted, StringComparison.OrdinalIgnoreCase));

    /// <param name="Name">What it is about, as the host reads it.</param>
    /// <param name="Text">As the player reads it.</param>
    /// <param name="Says">The same for the host, as the beginning of a sentence.</param>
    /// <param name="Then">What the host should know once it is done.</param>
    private sealed record Wish(ChangeKind Kind, string Name, string Text, string Says, string Then, uint What = 0, int Level = 0, int Rarity = 0);
}
