using Phylum.Launcher.Application.Games;
using Phylum.Launcher.Application.Guide;
using Phylum.Launcher.Application.Setup;
using Phylum.Launcher.Domain.Guide;

namespace Phylum.Launcher.Infrastructure.Tests.Guide;

public sealed class GameBookTests : IDisposable
{
    private readonly TemporaryFolders _folders = new();

    public void Dispose() => _folders.Dispose();

    [Fact]
    public async Task There_is_nothing_to_tell_without_the_game() => Assert.Null(await _folders.Get<IGameBookReader>().ReadAsync());

    [GameFact]
    public async Task Tells_all_about_heroes_enemies_and_planets()
    {
        await _folders.Get<GameService>().ChooseAsync(GameFactAttribute.Game!);
        foreach (var step in _folders.Get<IEnumerable<ISetupStep>>().OrderBy(step => step.Stage))
        {
            Assert.Null(await step.RunAsync(new Progress<double>(), default));
        }
        var book = (await _folders.Get<IGameBookReader>().ReadAsync())!;

        Assert.Equal(100, book.Heroes.Count);
        Assert.All(book.Heroes, hero =>
        {
            Assert.True(File.Exists(hero.PicturePath));
            Assert.Equal(Enum.GetValues<AbilityKind>(), hero.Abilities.Select(ability => ability.Kind));
            Assert.All(hero.Abilities, ability => Assert.Matches(@"^[^~\p{Co}]{20,}$", ability.Text));
        });
        Assert.All(book.Heroes.SelectMany(hero => hero.Abilities), ability => Assert.False(ability.Icon.IsEmpty, ability.Name));
        Assert.Equal((5, 3), (book.Emblems.Genesis.Count, book.Emblems.Classes.Count));
        var blitz = book.Heroes.Single(hero => hero.Id == "PC_EL_Rogue");
        Assert.Equal(("Blitz, the Storm Striker", Genesis.Plasma, HeroClass.Ravager, 1), (blitz.Title, blitz.Genesis, blitz.Class, blitz.UnlockLevel));
        Assert.Equal("Ride the Lightning", blitz.Abilities[1].Name);
        Assert.Equal((6, 70), (book.Enemies.Count(enemy => enemy.Kind == EnemyKind.Boss), book.Enemies.Count(enemy => enemy.Kind == EnemyKind.Captain)));
        Assert.All(book.Enemies, enemy => Assert.True(enemy.Picture.Span[1..4].SequenceEqual("PNG"u8), enemy.Name));
        Assert.Equal(24, book.Planets.Count);
        Assert.Equal(72, book.Planets.Sum(planet => planet.Visits.Count(visit => visit.End.Length > 0)));
        Assert.Equal(new Visit(1, "1-1", "Illust the Accelerator", IsBoss: false), book.Planets[0].Visits[0]);
    }
}
