namespace Phylum.Launcher.Application.Playing;

/// <summary>What the game server allows its players. At home nothing is held back: friends know each other, and the game is as it always was.</summary>
public sealed record ServerRules
{
    public static readonly ServerRules Home = new();

    /// <summary>Whether the server works out itself what a hero edit costs. Else the game says it, and a changed one can say anything.</summary>
    public bool AreHeroCostsChecked { get; init; }

    /// <summary>Whether players may only start levels up to the one after their last. Else the game says which.</summary>
    public bool AreLevelsChecked { get; init; }

    /// <summary>Whether the host hears of heroes that are suddenly elsewhere. Nothing is done about it: a very bad line can look the same.</summary>
    public bool AreJumpsWatched { get; init; }

    /// <summary>Whether everything that happens in a level is written down, for looking into faults. Several megabytes an hour for each level.</summary>
    public bool HasLiveLog { get; init; } = true;

    /// <summary>Each edit leaves two pictures on the disk. 0: no limit.</summary>
    public int HeroEditsPerHour { get; init; }

    /// <summary>Null: everybody writes as they like.</summary>
    public ChatRules? Chat { get; init; }

    /// <summary>What the host has changed about the game itself, as <see cref="GameRules.Clean"/> gives it.</summary>
    public IReadOnlyDictionary<string, string> Game { get; init; } = new Dictionary<string, string>();
}

/// <summary>The host can change all of it. What is here suits most servers.</summary>
public sealed record ChatRules
{
    /// <summary>So many messages at once, and then one each <see cref="SecondsBetween"/>. 0: no limit.</summary>
    public int MessagesAtOnce { get; set; } = 5;

    public double SecondsBetween { get; set; } = 2;

    /// <summary>In letters. The game itself takes 512 at most.</summary>
    public int LongestMessage { get; set; } = 250;

    /// <summary>The very same words again only after so long. 0: at any time.</summary>
    public double SecondsUntilSameAgain { get; set; } = 20;

    /// <summary>Who has so many messages refused within a minute is muted for a while. 0: never by itself.</summary>
    public int MuteAfterRefused { get; set; } = 10;

    public double MuteMinutes { get; set; } = 5;

    /// <summary>Whether all players on the server can talk to each other. Parties and matches always can.</summary>
    public bool Lobby { get; set; } = true;

    /// <summary>Messages with one of these in it do not go out. Whole words, in any case.</summary>
    public IList<string> BlockedWords { get; init; } = [];

    /// <summary>Invites to a party, counted apart. 0: no limit.</summary>
    public int InvitesAtOnce { get; set; } = 5;

    public double SecondsBetweenInvites { get; set; } = 10;

    /// <returns>What is wrong, in words for the one who wrote the settings.</returns>
    public IEnumerable<string> Problems()
    {
        const int most = 1000, longest = 512;
        const double day = 24 * 60 * 60;
        if (MessagesAtOnce is < 0 or > most || InvitesAtOnce is < 0 or > most || MuteAfterRefused is < 0 or > most)
        {
            yield return $"Chat: MessagesAtOnce, InvitesAtOnce and MuteAfterRefused go from 0 to {most}.";
        }
        if (LongestMessage is < 1 or > longest)
        {
            yield return $"Chat: LongestMessage goes from 1 to {longest}.";
        }
        if (!IsTime(SecondsBetween) || !IsTime(SecondsUntilSameAgain) || !IsTime(SecondsBetweenInvites) || !IsTime(MuteMinutes * 60))
        {
            yield return "Chat: the times go from 0 to a day.";
        }
        if (BlockedWords.Any(word => string.IsNullOrWhiteSpace(word) || word.Contains(',', StringComparison.Ordinal)))
        {
            yield return "Chat: BlockedWords are words, without a comma in them.";
        }

        static bool IsTime(double seconds) => seconds is >= 0 and <= day;
    }
}
