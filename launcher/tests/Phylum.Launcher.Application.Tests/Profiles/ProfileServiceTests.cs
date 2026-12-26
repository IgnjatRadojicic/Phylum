using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Application.Tests.Profiles;

public class ProfileServiceTests
{
    private readonly Computer _home = new();

    [Fact]
    public async Task A_new_profile_is_stored_and_in_use()
    {
        await _home.Service.CreateAsync("Mirelle");
        var second = await _home.Service.CreateAsync("Tovan");
        var roster = await _home.Service.GetAsync();
        Assert.Equal(["Mirelle", "Tovan"], roster.Profiles.Select(p => p.Name.Value));
        Assert.Equal(second.Value, roster.Current);
    }

    [Theory]
    [InlineData("", ProfileError.InvalidName)]
    [InlineData("mirelle", ProfileError.NameTaken)]
    public async Task A_bad_name_is_refused(string name, ProfileError expected)
    {
        await _home.Service.CreateAsync("Mirelle");
        Assert.Equal(expected, (await _home.Service.CreateAsync(name)).Error);
        Assert.Single((await _home.Service.GetAsync()).Profiles);
    }

    [Fact]
    public async Task Renaming_may_change_only_the_case()
    {
        var profile = (await _home.Service.CreateAsync("Mirelle")).Value!;
        await _home.Service.CreateAsync("Tovan");
        Assert.True((await _home.Service.RenameAsync(profile.Id, "MIRELLE")).IsSuccess);
        Assert.Equal(ProfileError.NameTaken, (await _home.Service.RenameAsync(profile.Id, "Tovan")).Error);
        Assert.Equal(ProfileError.NotFound, (await _home.Service.RenameAsync(ProfileId.New(), "Oskren")).Error);
        Assert.Equal("MIRELLE", (await _home.Service.GetAsync()).Find(profile.Id)?.Name.Value);
    }

    [Fact]
    public async Task A_picture_is_remembered_and_can_be_taken_back()
    {
        var profile = (await _home.Service.CreateAsync("Mirelle")).Value!;
        await _home.Service.ChoosePictureAsync(profile.Id, ProfilePicture.All[4]);
        await _home.Service.RenameAsync(profile.Id, "Tovan");
        Assert.Equal(ProfilePicture.All[4], (await _home.Service.GetAsync()).Current?.Picture);

        await _home.Service.ChoosePictureAsync(profile.Id, null);
        Assert.Null((await _home.Service.GetAsync()).Current?.Picture);
        Assert.Equal(ProfileError.NotFound, (await _home.Service.ChoosePictureAsync(ProfileId.New(), null)).Error);
    }

    [Fact]
    public async Task The_profile_in_use_is_remembered()
    {
        var first = (await _home.Service.CreateAsync("Mirelle")).Value!;
        await _home.Service.CreateAsync("Tovan");
        await _home.Service.UseAsync(first.Id);
        Assert.Equal(first, (await _home.Service.GetAsync()).Current);
        Assert.Equal(ProfileError.NotFound, (await _home.Service.UseAsync(ProfileId.New())).Error);
    }

    [Fact]
    public async Task A_deleted_profile_and_its_progress_do_not_come_back()
    {
        var first = (await _home.Service.CreateAsync("Mirelle")).Value!;
        var second = (await _home.Service.CreateAsync("Tovan")).Value!;
        _home.Saves.Saves[second.Save] = ("Tovan", []);

        Assert.Equal(second, (await _home.Service.DeleteAsync(second.Id)).Value);
        Assert.Empty(await _home.Service.AdoptSavesAsync());
        var roster = await _home.Service.GetAsync();
        Assert.Equal([first], roster.Profiles);
        Assert.Equal(first, roster.Current);
        Assert.Equal(ProfileError.NotFound, (await _home.Service.DeleteAsync(second.Id)).Error);
    }

    [Fact]
    public async Task A_profile_stays_while_something_uses_the_progress()
    {
        var profile = (await _home.Service.CreateAsync("Mirelle")).Value!;
        _home.Saves.Saves[profile.Save] = ("Mirelle", [1]);
        _home.Saves.IsInUse = true;
        Assert.Equal(ProfileError.InUse, (await _home.Service.DeleteAsync(profile.Id)).Error);
        Assert.Single((await _home.Service.GetAsync()).Profiles);
        Assert.Single(_home.Saves.Saves);
    }

    [Fact]
    public async Task An_import_keeps_a_copy_of_a_save_that_lost_its_profile()
    {
        _home.File.Content = new ExportedProfile(ProfileId.New(), new FixedName("Tovan").Suggest(), ProfileKey.New(), [5]);
        _home.Saves.Saves[SaveKey.For(_home.File.Content.Id)] = ("Tovan", [9]);
        Assert.True((await _home.Service.ImportAsync(Stream.Null)).IsSuccess);
        Assert.Equal([9], Assert.Single(_home.Saves.Copies));
    }

    [Fact]
    public async Task A_suggested_name_is_free()
    {
        await _home.Service.CreateAsync("Newcomer");
        Assert.Equal("Newcomer-2", (await _home.Service.SuggestNameAsync()).Value);
    }

    [Fact]
    public async Task A_profile_moves_to_another_computer_with_its_key_and_progress()
    {
        var profile = (await _home.Service.CreateAsync("Mirelle")).Value!;
        _home.Saves.Saves[profile.Save] = ("Mirelle", [1, 2, 3]);
        await _home.Service.ExportAsync(profile.Id, Stream.Null);

        var other = new Computer { File = { Content = _home.File.Content } };
        await other.Service.CreateAsync("Mirelle");
        var moved = (await other.Service.ImportAsync(Stream.Null)).Value!;

        Assert.Equal(profile.Id, moved.Id);
        Assert.True(profile.Key.Matches(moved.Key));
        Assert.Equal("Mirelle-2", moved.Name.Value);
        Assert.Equal([1, 2, 3], other.Saves.Saves[moved.Save].Content);
    }

    [Fact]
    public async Task Importing_never_replaces_progress()
    {
        var profile = (await _home.Service.CreateAsync("Mirelle")).Value!;
        await _home.Service.ExportAsync(profile.Id, Stream.Null);
        _home.Saves.Saves[profile.Save] = ("Mirelle", [9]);
        Assert.Equal(ProfileError.AlreadyHere, (await _home.Service.ImportAsync(Stream.Null)).Error);
        Assert.Equal([9], _home.Saves.Saves[profile.Save].Content);
    }

    [Fact]
    public async Task An_import_that_failed_halfway_can_be_repeated()
    {
        _home.File.Content = new ExportedProfile(ProfileId.New(), new FixedName("Tovan").Suggest(), ProfileKey.New(), [5]);
        _home.Profiles.Fails = true;
        await Assert.ThrowsAsync<IOException>(() => _home.Service.ImportAsync(Stream.Null));
        _home.Profiles.Fails = false;
        Assert.True((await _home.Service.ImportAsync(Stream.Null)).IsSuccess);
    }

    [Fact]
    public async Task An_import_that_failed_halfway_is_adopted_as_the_same_profile()
    {
        var exported = new ExportedProfile(ProfileId.New(), new FixedName("Tovan").Suggest(), ProfileKey.New(), [5]);
        _home.File.Content = exported;
        _home.Profiles.Fails = true;
        await Assert.ThrowsAsync<IOException>(() => _home.Service.ImportAsync(Stream.Null));
        _home.Profiles.Fails = false;
        Assert.Equal(exported.Id, Assert.Single(await _home.Service.AdoptSavesAsync()).Id);
    }

    [Fact]
    public async Task A_foreign_file_is_refused() =>
        Assert.Equal(ProfileError.UnreadableFile, (await _home.Service.ImportAsync(Stream.Null)).Error);

    [Fact]
    public async Task Saves_from_before_the_launcher_get_a_profile_once()
    {
        _home.Saves.Saves[Save("one@example.com")] = ("Oskren", []);
        _home.Saves.Saves[Save("two@example.com")] = ("Oskren", []);
        _home.Saves.Saves[Save("three@example.com")] = ("<odd>", []);
        var adopted = await _home.Service.AdoptSavesAsync();
        Assert.Equal(["Newcomer", "Oskren", "Oskren-2"], adopted.Select(p => p.Name.Value).Order());
        Assert.Contains(adopted, p => p.Save == Save("one@example.com"));
        Assert.Empty(await _home.Service.AdoptSavesAsync());
    }

    private static SaveKey Save(string text) => SaveKey.TryCreate(text, out var key) ? key : throw new ArgumentException(text);

    private sealed class Computer
    {
        public Computer() => Service = new ProfileService(Profiles, Saves, File, new FixedName("Newcomer"));

        public MemoryProfileStore Profiles { get; } = new();

        public MemorySaveStore Saves { get; } = new();

        public MemoryProfileFile File { get; } = new();

        public ProfileService Service { get; }
    }
}
