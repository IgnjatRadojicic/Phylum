using System.IO.Compression;
using System.Text;
using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Domain.Profiles;
using Phylum.Launcher.Infrastructure.Profiles;

namespace Phylum.Launcher.Infrastructure.Tests.Profiles;

public sealed class ProfileStorageTests : IDisposable
{
    private readonly TemporaryFolders _home = new();
    private readonly TemporaryFolders _other = new();

    private ProfileService Service => _home.Get<ProfileService>();

    public void Dispose()
    {
        _home.Dispose();
        _other.Dispose();
    }

    [Fact]
    public async Task Profiles_come_back_as_they_were()
    {
        var first = (await Service.CreateAsync("Mirelle")).Value!;
        await Service.CreateAsync("Tovan");
        await Service.UseAsync(first.Id);
        await Service.ChoosePictureAsync(first.Id, ProfilePicture.All[16]);

        var roster = await Service.GetAsync();
        Assert.Equal([ProfilePicture.All[16], null], roster.Profiles.Select(p => p.Picture));
        Assert.Equal(["Mirelle", "Tovan"], roster.Profiles.Select(p => p.Name.Value));
        Assert.Equal((first.Id, first.Name, first.Save), (roster.Current!.Id, roster.Current.Name, roster.Current.Save));
        Assert.True(first.Key.Matches(roster.Current.Key));
        Assert.Equal([_home.ProfilesPath], Directory.GetFiles(_home.Folders.Data));
    }

    [Fact]
    public async Task Only_this_user_can_read_the_keys()
    {
        await Service.CreateAsync("Mirelle");
        if (!OperatingSystem.IsWindows())
        {
            Assert.Equal(UnixFileMode.UserRead | UnixFileMode.UserWrite, File.GetUnixFileMode(_home.ProfilesPath));
        }
    }

    [Theory]
    [InlineData("{ half a fi")]
    [InlineData("null")]
    [InlineData("""{"version":1,"profiles":[null]}""")]
    [InlineData("""{"version":1,"profiles":[{"id":"6f9619ff-8b86-d011-b42d-00c04fc964ff","name":"Mirelle","key":"AAAA","save":"a"}]}""")]
    public async Task A_damaged_list_is_set_aside_and_not_lost(string content)
    {
        Directory.CreateDirectory(_home.Folders.Data);
        await File.WriteAllTextAsync(_home.ProfilesPath, content);
        Assert.Empty((await Service.GetAsync()).Profiles);
        await Service.CreateAsync("Tovan");
        var aside = Assert.Single(Directory.GetFiles(_home.Folders.Data, "*damaged*"));
        Assert.Equal(content, await File.ReadAllTextAsync(aside));
    }

    [Fact]
    public async Task A_list_from_a_newer_launcher_is_left_alone()
    {
        Directory.CreateDirectory(_home.Folders.Data);
        await File.WriteAllTextAsync(_home.ProfilesPath, """{"version":2,"profiles":[]}""");
        await Assert.ThrowsAsync<NotSupportedException>(() => Service.CreateAsync("Mirelle"));
        Assert.True(File.Exists(_home.ProfilesPath));
    }

    [Fact]
    public async Task The_servers_accounts_become_profiles()
    {
        Assert.Empty(await Service.AdoptSavesAsync());
        _home.AddServerSave("someone@example.com", "Oskren");
        await File.WriteAllTextAsync(Path.Combine(_home.Folders.Saves, "PLACEHOLDER"), "");
        await File.WriteAllTextAsync(_home.SavePath("broken"), "<user><acc");
        await File.WriteAllTextAsync(_home.SavePath("other"), "<config/>");
        var profile = Assert.Single(await Service.AdoptSavesAsync());
        Assert.Equal(("Oskren", "someone@example.com"), (profile.Name.Value, profile.Save.Value));
        Assert.Equal("2-4", (await Service.GetProgressAsync())[profile.Save].NextLevel);
    }

    [Fact]
    public async Task A_profile_moves_with_its_progress_but_never_the_password()
    {
        _home.AddServerSave("someone@example.com", "Oskren", "hunter2");
        var profile = Assert.Single(await Service.AdoptSavesAsync());
        using var file = new MemoryStream();
        await Service.ExportAsync(profile.Id, file);

        file.Position = 0;
        using (var zip = new ZipArchive(file, ZipArchiveMode.Read, leaveOpen: true))
        {
            foreach (var entry in zip.Entries)
            {
                var text = await new StreamReader(entry.Open()).ReadToEndAsync();
                Assert.DoesNotContain("hunter2", text, StringComparison.Ordinal);
                Assert.DoesNotContain("someone@example.com", text, StringComparison.Ordinal);
            }
        }
        file.Position = 0;
        var moved = (await _other.Get<ProfileService>().ImportAsync(file)).Value!;
        Assert.Equal(profile.Id, moved.Id);
        Assert.Contains("<chain_progression>7<", await File.ReadAllTextAsync(_other.SavePath(moved.Save.Value)), StringComparison.Ordinal);
        Assert.Contains("hunter2", await File.ReadAllTextAsync(_home.SavePath("someone@example.com")), StringComparison.Ordinal);
    }

    [Fact]
    public async Task A_file_with_a_password_opens_with_that_one_only()
    {
        _home.AddServerSave("someone@example.com", "Oskren");
        var profile = Assert.Single(await Service.AdoptSavesAsync());
        using var file = new MemoryStream();
        await Service.ExportAsync(profile.Id, file, "correct horse");
        Assert.DoesNotContain("profile.json", Encoding.Latin1.GetString(file.ToArray()), StringComparison.Ordinal);

        Assert.Equal(ProfileError.PasswordNeeded, await ImportAsync(null));
        Assert.Equal(ProfileError.PasswordNeeded, await ImportAsync(""));
        Assert.Equal(ProfileError.WrongPassword, await ImportAsync("Correct horse"));
        Assert.Null(await ImportAsync("correct horse"));
        Assert.True(profile.Key.Matches((await _other.Get<ProfileService>().GetAsync()).Current!.Key));

        async Task<ProfileError?> ImportAsync(string? password)
        {
            file.Position = 0;
            return (await _other.Get<ProfileService>().ImportAsync(file, password)).Error;
        }
    }

    [Fact]
    public async Task A_locked_file_that_was_changed_does_not_open()
    {
        var profile = (await Service.CreateAsync("Mirelle")).Value!;
        using var file = new MemoryStream();
        await Service.ExportAsync(profile.Id, file, "correct horse");
        var content = file.ToArray();
        content[^1] ^= 1;
        Assert.Equal(ProfileError.WrongPassword, (await _other.Get<ProfileService>().ImportAsync(new MemoryStream(content), "correct horse")).Error);
        Assert.Equal(ProfileError.WrongPassword, (await _other.Get<ProfileService>().ImportAsync(new MemoryStream(content[..30]), "correct horse")).Error);
    }

    [Theory]
    [InlineData("<config/>")]
    [InlineData("""<!DOCTYPE user [<!ENTITY x SYSTEM "file:///etc/passwd">]><user><name>&x;</name><account/></user>""")]
    public async Task Progress_that_is_no_save_is_refused(string progress)
    {
        using var file = await Exported(Encoding.UTF8.GetBytes(progress));
        Assert.Equal(ProfileError.UnreadableFile, (await Service.ImportAsync(file)).Error);
        Assert.False(Directory.Exists(_home.Folders.Saves));
    }

    [Fact]
    public async Task A_file_that_unpacks_without_end_is_refused()
    {
        using var file = await Exported(new byte[(64 * 1024 * 1024) + 1]);
        Assert.True(file.Length < 1024 * 1024);
        Assert.Equal(ProfileError.UnreadableFile, (await Service.ImportAsync(file)).Error);
    }

    [Fact]
    public async Task Any_other_file_is_refused()
    {
        using var file = new MemoryStream([1, 2, 3, 4]);
        Assert.Equal(ProfileError.UnreadableFile, (await Service.ImportAsync(file)).Error);
    }

    [Fact]
    public void Every_name_it_can_suggest_is_valid() =>
        Assert.All(
            RandomNameSuggester.First.SelectMany(a => RandomNameSuggester.Second.Select(b => $"{a} {b}")),
            text => Assert.True(ProfileName.TryCreate(text, out _), text));

    private static async Task<MemoryStream> Exported(byte[] progress)
    {
        var file = new MemoryStream();
        var profile = new ExportedProfile(ProfileId.New(), new RandomNameSuggester().Suggest(), ProfileKey.New(), progress);
        await new ZipProfileFile().WriteAsync(file, profile, null, CancellationToken.None);
        file.Position = 0;
        return file;
    }
}
