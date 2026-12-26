using Phylum.Launcher.Domain.Friends;
using Phylum.Launcher.Domain.Profiles;
using Phylum.Launcher.Domain.Servers;

namespace Phylum.Launcher.Domain.Tests.Servers;

public class ServerAddressTests
{
    private readonly KeyFingerprint _key = KeyFingerprint.Of(ProfileKey.New().PublicKey.Span);

    [Theory]
    [InlineData("Play.Example.com", 42200, "phylum://play.example.com/")]
    [InlineData("203.0.113.7", 4300, "phylum://203.0.113.7:4300/")]
    [InlineData("2001:db8::7", 42200, "phylum://[2001:db8::7]/")]
    [InlineData("2001:db8::7", 4300, "phylum://[2001:db8::7]:4300/")]
    public void Can_be_written_and_read(string host, int port, string start)
    {
        Assert.True(ServerAddress.TryCreate(host, port, _key, out var address));
        Assert.StartsWith(start, address.ToString(), StringComparison.Ordinal);

        Assert.True(ServerAddress.TryRead($"  <{address}>.\n", out var read));
        Assert.Equal(address, read);
    }

    [Fact]
    public void A_letter_typed_wrong_is_noticed()
    {
        Assert.True(ServerAddress.TryCreate("play.example.com", 42200, _key, out var address));
        var text = address.ToString();
        for (var i = text.LastIndexOf('/') + 1; i < text.Length; ++i)
        {
            Assert.False(ServerAddress.TryRead(text[..i] + (text[i] == 'a' ? 'b' : 'a') + text[(i + 1)..], out _));
        }
        Assert.False(ServerAddress.TryRead(text[..^1], out _));
    }

    [Theory]
    [InlineData(null, 42200)]
    [InlineData("", 42200)]
    [InlineData("two words", 42200)]
    [InlineData("a/b", 42200)]
    [InlineData("play.example.com", 0)]
    [InlineData("play.example.com", 70000)]
    public void Refuses_what_is_no_place(string? host, int port) => Assert.False(ServerAddress.TryCreate(host, port, _key, out _));

    [Theory]
    [InlineData(null)]
    [InlineData("phylum://")]
    [InlineData("phylum://play.example.com")]
    [InlineData("phylum://play.example.com/")]
    [InlineData("phylum://play.example.com:x/abc")]
    [InlineData("https://play.example.com/abc")]
    public void Refuses_what_is_no_address(string? text) => Assert.False(ServerAddress.TryRead(text, out _));
}

public class RecoveryCodeTests
{
    [Fact]
    public void Is_read_as_people_type_it()
    {
        var code = RecoveryCode.New();
        var text = code.ToCode();
        Assert.Matches("^([a-z2-9]{5}-){4}[a-z2-9]{5}$", text);

        foreach (var typed in new[] { text, text.ToUpperInvariant(), text.Replace('-', ' '), $" {text}\n" })
        {
            Assert.True(RecoveryCode.TryRead(typed, out var read));
            Assert.Equal(code.Hash, read.Hash);
        }
        Assert.NotEqual(code.Hash, RecoveryCode.New().Hash);
        Assert.DoesNotContain(text, code.ToString(), StringComparison.Ordinal);
    }

    [Theory]
    [InlineData(null)]
    [InlineData("")]
    [InlineData("abcde")]
    [InlineData("abcde-abcde-abcde-abcde-abc!e")]
    public void Refuses_what_is_none(string? text) => Assert.False(RecoveryCode.TryRead(text, out _));
}
