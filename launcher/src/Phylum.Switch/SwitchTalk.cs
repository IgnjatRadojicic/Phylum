using System.Text.Json.Serialization;

namespace Phylum.Switch;

/// <summary>What the switch tells the panel. Both programs are built from this one file.</summary>
/// <param name="Doing">What was asked for last and is not finished: stopping can take a minute, as everybody gets their progress first.</param>
/// <param name="Problem">Why the last one did not work, in words for the host.</param>
internal sealed record SwitchStatus(IReadOnlyList<ServiceStatus> Services, SwitchAct? Doing = null, string? Problem = null);

/// <param name="Name">As compose.yaml calls it: "door", "fleet-1" and so on.</param>
/// <param name="Processor">In percent of one processor.</param>
internal sealed record ServiceStatus(string Name, bool IsRunning, DateTimeOffset? Since = null, double Processor = 0, long Memory = 0, long MemoryLimit = 0);

internal enum SwitchAct
{
    Start,
    Stop,
    Restart,
}

/// <param name="Next">To be given at the next question, for what has come since.</param>
internal sealed record LogPart(IReadOnlyList<LogLine> Lines, string Next);

internal sealed record LogLine(DateTimeOffset At, string Text);

[JsonSourceGenerationOptions(PropertyNamingPolicy = JsonKnownNamingPolicy.CamelCase, UseStringEnumConverter = true)]
[JsonSerializable(typeof(SwitchStatus))]
[JsonSerializable(typeof(LogPart))]
internal sealed partial class SwitchJson : JsonSerializerContext;
