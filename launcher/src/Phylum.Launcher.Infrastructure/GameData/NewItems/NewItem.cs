using System.Text;
using AssetData.Parser;

namespace Phylum.Launcher.Infrastructure.GameData.NewItems;

/// <summary>One of the unique items that the server adds (docs/variants.md), as the game has to know it to show its name and bonuses.</summary>
/// <param name="Number">The game's own go up to 10245.</param>
/// <param name="Class">Such as "sentinel", or empty if it is for every class.</param>
/// <param name="Ability">What it raises to <paramref name="Rank"/>.</param>
/// <param name="Bonuses">By the server's names, in percent.</param>
internal sealed record NewItem(ushort Number, uint Level, string Class, string Science, string Ability, uint Rank, IReadOnlyDictionary<string, float> Bonuses)
{
    /// <summary>The unique item of the player's game that serves as the form: for the same slot, with one class, one science and one ability.</summary>
    public const string Form = "LootSuffix10211";

    private const int FormNumber = 10211, FormSize = 674, TextsAt = 580, BonusesAt = 56, BonusesEnd = 440;
    private const uint FirstNumber = 10240;

    private static readonly Dictionary<string, uint> Classes = new() { [""] = 0, ["sentinel"] = 1, ["ravager"] = 2, ["tempest"] = 4 };
    private static readonly Dictionary<string, uint> Sciences = new() { ["cyber"] = 1, ["chrono"] = 2, ["bio"] = 4, ["plasma"] = 8, ["necro"] = 16 };

    /// <summary>Where each bonus stands, found by comparing the game's items with what they give.</summary>
    private static readonly Dictionary<string, int> Places = new()
    {
        ["Strength"] = 56, ["Dexterity"] = 60, ["Mind"] = 64, ["MaxHealth"] = 72, ["MaxMana"] = 76, ["PhysicalDefense"] = 84, ["EnergyDefense"] = 92,
        ["CriticalRating"] = 96, ["CriticalDamageIncrease"] = 144, ["AttackSpeedScale"] = 148, ["CooldownScale"] = 152, ["LifeSteal"] = 196,
        ["AoEDamage"] = 204, ["TechnologyTypeDamage"] = 208, ["SpacetimeTypeDamage"] = 212, ["LifeTypeDamage"] = 216, ["ElementsTypeDamage"] = 220,
        ["SupernaturalTypeDamage"] = 224, ["BuffDuration"] = 256, ["ManaSteal"] = 264, ["AoeRadius"] = 304, ["PetDamage"] = 308, ["PetHealth"] = 312,
        ["OverdriveBuildup"] = 332, ["ImmuneToBurning"] = 380, ["ImmuneToRooted"] = 384, ["DoTDamageDoneIncrease"] = 396, ["ChannelTimeDecrease"] = 424,
        ["AoEDurationIncrease"] = 436,
    };

    public string AssetName => $"LootSuffix{Number}";

    /// <summary>The number of its name in our table of texts.</summary>
    public uint NameId => Number - FirstNumber;

    /// <exception cref="InvalidDataException">The form is not as we know it.</exception>
    public byte[] Fill(byte[] form)
    {
        if (form.Length != FormSize || BitConverter.ToUInt32(form) != FormNumber)
        {
            throw new InvalidDataException($"{Form} has another form.");
        }
        var item = form[..TextsAt];
        item.AsSpan(BonusesAt..BonusesEnd).Clear();
        Put(0, Number);
        Put(4, NameId);
        Put(12, DbpfReader.FnvHash(NewItemTexts.Table));
        Put(20, Level);
        Put(544, DbpfReader.FnvHash(Ability));
        Put(556, Rank);
        Put(572, Classes[Class]);
        Put(576, Sciences[Science]);
        if (Class.Length == 0)
        {
            item.AsSpan(36, 8).Clear(); // No list of classes
        }
        foreach (var (name, share) in Bonuses)
        {
            BitConverter.TryWriteBytes(item.AsSpan(Places[name]), share);
        }
        return [.. item, .. Texts(form.AsSpan(TextsAt))];

        void Put(int at, uint value) => BitConverter.TryWriteBytes(item.AsSpan(at), value);
    }

    public static byte[] WithLongerEffects(byte[] item, float share)
    {
        BitConverter.TryWriteBytes(item.AsSpan(Places["ChannelTimeDecrease"]), 0f);
        BitConverter.TryWriteBytes(item.AsSpan(Places["BuffDuration"]), share);
        return item;
    }

    /// <summary>The same once more as texts. Those in lists have four bytes of no meaning before them.</summary>
    private byte[] Texts(ReadOnlySpan<byte> form)
    {
        var texts = Encoding.Latin1.GetString(form);
        Change("LootUniqueSuffixNames!0x000027e3", $"{NewItemTexts.Table}!0x{NameId:x8}");
        Change("plasma", Science);
        Change("FireRavagerSupport, 5", $"{Ability}, {Rank}");
        if (Class.Length > 0)
        {
            Change("ravager", Class);
        }
        else
        {
            const int noMeaning = 4;
            var at = texts.IndexOf("ravager\0", StringComparison.Ordinal) - noMeaning;
            texts = texts.Remove(at, noMeaning + "ravager\0".Length);
        }
        return Encoding.Latin1.GetBytes(texts);

        void Change(string from, string to)
        {
            var at = texts.IndexOf(from + '\0', StringComparison.Ordinal);
            texts = at >= 0 ? string.Concat(texts.AsSpan(0, at), to, texts.AsSpan(at + from.Length)) : throw new InvalidDataException($"{Form} has another form.");
        }
    }
}
