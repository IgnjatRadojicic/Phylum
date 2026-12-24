using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Domain.Tests.Profiles;

public class ProfileRosterTests
{
    private readonly Profile _first = Profile.Create(Name("Mirelle"));
    private readonly Profile _second = Profile.Create(Name("Tovan"));

    [Fact]
    public void Uses_the_first_profile_until_told_otherwise()
    {
        var roster = new ProfileRoster();
        Assert.Null(roster.Current);
        roster.Add(_first);
        roster.Add(_second);
        Assert.Equal(_first, roster.Current);
        roster.Use(_second.Id);
        Assert.Equal(_second, roster.Current);
    }

    [Fact]
    public void Falls_back_to_the_first_if_the_one_in_use_is_gone() =>
        Assert.Equal(_first, new ProfileRoster([_first, _second], ProfileId.New()).Current);

    [Fact]
    public void Refuses_a_second_profile_with_the_same_id_name_or_save()
    {
        var roster = new ProfileRoster([_first], null);
        Assert.Throws<InvalidOperationException>(() => roster.Add(_second with { Id = _first.Id }));
        Assert.Throws<InvalidOperationException>(() => roster.Add(_second with { Name = Name("MIRELLE") }));
        Assert.Throws<InvalidOperationException>(() => roster.Add(_second with { Save = _first.Save }));
    }

    [Fact]
    public void Renames_the_one_in_use_and_keeps_its_save()
    {
        var roster = new ProfileRoster([_first, _second], _first.Id);
        roster.Rename(_first.Id, Name("mirelle"));
        Assert.Equal("mirelle", roster.Current?.Name.Value);
        Assert.Equal(_first.Save, roster.Current?.Save);
        Assert.Throws<InvalidOperationException>(() => roster.Rename(_first.Id, _second.Name));
    }

    [Fact]
    public void Numbers_a_name_that_is_taken()
    {
        var roster = new ProfileRoster([_first, Profile.Create(Name("Mirelle 2"))], null);
        Assert.Equal("Mirelle 3", roster.FreeName(Name("Mirelle")).Value);
        Assert.Equal("Oskren", roster.FreeName(Name("Oskren")).Value);
    }

    private static ProfileName Name(string text) => ProfileName.TryCreate(text, out var name) ? name : throw new ArgumentException(text);
}
