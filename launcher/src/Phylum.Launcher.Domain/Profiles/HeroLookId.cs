namespace Phylum.Launcher.Domain.Profiles;

/// <summary>What the game and its server know a look by: the hero's number in the save, and the look's (<see cref="HeroLook.Number"/>).</summary>
public readonly record struct HeroLookId(uint Hero, uint Number);
