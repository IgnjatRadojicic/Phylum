namespace Phylum.Launcher.Infrastructure.Tests;

/// <summary>
/// A test that needs the real game, which is not ours to put in the repository. It runs only where PHYLUM_TEST_GAME names
/// the folder of one.
/// </summary>
[AttributeUsage(AttributeTargets.Method)]
internal sealed class GameFactAttribute : FactAttribute
{
    public GameFactAttribute() => Skip = Game is null ? "PHYLUM_TEST_GAME is not set" : null;

    public static string? Game => Environment.GetEnvironmentVariable("PHYLUM_TEST_GAME") is { Length: > 0 } folder ? folder : null;
}
