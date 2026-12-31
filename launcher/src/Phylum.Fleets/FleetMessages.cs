using System.Text.Json.Serialization;
using Phylum.Launcher.Application.Playing;

namespace Phylum.Fleets;

internal enum FleetMessage : byte
{
    /// <summary>The fleet, first of all: who it is.</summary>
    Hello = 1,

    /// <summary>The door: how the game server is to be started.</summary>
    Start = 2,

    /// <summary>The fleet: the game server runs.</summary>
    Ready = 3,

    /// <summary>The door: do this.</summary>
    Order = 4,

    /// <summary>The fleet: how that went.</summary>
    Done = 5,

    /// <summary>Either: one packet of a guest's game.</summary>
    Packet = 6,

    /// <summary>Either: a player's progress. The door sends it before it lets them in, empty for one who has none. The fleet sends what is new.</summary>
    Save = 7,

    /// <summary>Either: how one changed hero looks. Before the save that names it.</summary>
    Look = 8,

    /// <summary>The fleet: the game server says something that the host should know, such as that somebody's hero jumps about.</summary>
    Notice = 9,
}

/// <param name="Version">Of these messages. Door and fleet come from one release, but an update may have reached only one of them.</param>
internal sealed record FleetHello(int Version);

/// <param name="Name">How the door calls it. Only for the fleet's own log.</param>
internal sealed record FleetStart(string Name, int Guests, ServerRules Rules);

internal sealed record FleetReady(int Web, int Redirector, int Quality, IReadOnlyList<int> Connections, IReadOnlyList<int> Levels);

internal enum FleetAct
{
    /// <summary>Do you still answer?</summary>
    Ping,
    OpenLine,
    CloseLine,

    /// <summary>A connection for a guest. The fleet makes it and brings it to the door, with <see cref="FleetOrder.Token"/> in front.</summary>
    Connect,
    Admit,
    Mute,

    /// <summary><see cref="FleetOrder.Name"/> is what the host says to everybody.</summary>
    Say,

    /// <summary>Let go of a player, and bring everything of theirs back.</summary>
    Release,

    /// <summary>The host gives the player something or takes it from them: <see cref="FleetOrder.Change"/>. The save comes back before the answer.</summary>
    Change,

    /// <summary>The door has it all: delete the copy.</summary>
    Forget,

    /// <summary>Save everybody and end.</summary>
    Stop,
}

/// <param name="Guest">The address by which the game server knows them.</param>
internal sealed record FleetOrder(int Id, FleetAct Act, string? Guest = null, int Port = 0, byte[]? Token = null, string? Save = null, string? Name = null, int? Picture = null,
    string? Ticket = null, double? Seconds = null, AccountChange? Change = null, bool ShowsNewItems = false);

/// <param name="Answer">To a change.</param>
internal sealed record FleetDone(int Id, bool IsDone, ChangeAnswer? Answer = null);

[JsonSourceGenerationOptions(PropertyNamingPolicy = JsonKnownNamingPolicy.CamelCase, UseStringEnumConverter = true, DefaultIgnoreCondition = JsonIgnoreCondition.WhenWritingNull)]
[JsonSerializable(typeof(FleetHello))]
[JsonSerializable(typeof(FleetStart))]
[JsonSerializable(typeof(FleetReady))]
[JsonSerializable(typeof(FleetOrder))]
[JsonSerializable(typeof(FleetDone))]
internal sealed partial class FleetJson : JsonSerializerContext;
