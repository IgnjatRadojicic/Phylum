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

    [Theory]
    [InlineData("play.example.com", "play.example.com", 42200)]
    [InlineData("  Play.Example.com.\n", "play.example.com", 42200)]
    [InlineData("phylum://play.example.com/", "play.example.com", 42200)]
    [InlineData("play.example.com:4300", "play.example.com", 4300)]
    [InlineData("203.0.113.7", "203.0.113.7", 42200)]
    [InlineData("[2001:db8::7]:4300", "2001:db8::7", 4300)]
    public void The_name_alone_is_enough(string text, string host, int port)
    {
        Assert.True(ServerAddress.TryRead(text, out var address));

        Assert.Equal((host, port, null), (address.Host, address.Port, address.Key));
        Assert.True(ServerAddress.TryRead(address.ToString(), out var again));
        Assert.Equal(address, again);
    }

    [Fact]
    public void A_friends_code_is_no_address()
    {
        var code = Invitation.Create([new System.Net.IPEndPoint(System.Net.IPAddress.Loopback, 42200)], _key, DateTimeOffset.UtcNow.AddHours(1)).ToCode();

        Assert.False(ServerAddress.TryRead(code, out _));
        Assert.False(ServerAddress.TryRead(code[..20], out _));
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
    [InlineData("play")]
    [InlineData("play example.com")]
    [InlineData("play.example.com/some/page")]
    [InlineData("play.example.com:99999")]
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

    [Fact]
    public void The_same_code_gives_the_same_keys_everywhere()
    {
        // Worked out once and written down here: on another system, or with a newer .NET, it must not come out differently
        Assert.True(RecoveryCode.TryRead("cvvgx-qyqsx-mmb9n-hxx4j-h83q5", out var code));
        Assert.Equal("f8d87aff171b230ef63fc954890051ef5be1eb71840ecb3fef8070fcfe5f4327", code.Hash);
    }

    [Fact]
    public void A_proof_holds_for_one_server_and_one_player_only()
    {
        var (server, player, other) = (NewKey(), NewKey(), NewKey());
        var code = RecoveryCode.New();
        var proof = RecoveryProof.Of(code, server, player);

        Assert.Equal(code.Hash, proof.Check(server, player));
        Assert.Null(proof.Check(other, player));  // A server that poses as this one can do nothing with it
        Assert.Null(proof.Check(server, other));
        Assert.Null((proof with { PublicKey = RecoveryProof.Of(RecoveryCode.New(), server, player).PublicKey }).Check(server, player));
        Assert.Null(new RecoveryProof([], []).Check(server, player));
        Assert.Null(new RecoveryProof([1, 2, 3], [4]).Check(server, player));
        Assert.Null(new RecoveryProof(null!, null!).Check(server, player));

        static KeyFingerprint NewKey() => KeyFingerprint.Of(ProfileKey.New().PublicKey.Span);
    }
}
