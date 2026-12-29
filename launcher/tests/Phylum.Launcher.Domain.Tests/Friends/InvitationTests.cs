using System.Net;
using Phylum.Launcher.Domain.Friends;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Domain.Tests.Friends;

public class InvitationTests
{
    private static readonly DateTimeOffset Later = new(2026, 12, 26, 1, 2, 30, TimeSpan.Zero);

    private static readonly KeyFingerprint Host = KeyFingerprint.Of(ProfileKey.New().PublicKey.Span);

    private static readonly IPEndPoint Home = new(IPAddress.Parse("0.0.7.9"), 42200), Away = new(IPAddress.Parse("2001:db8::1"), 65535);

    [Fact]
    public void A_code_brings_everything_across()
    {
        var sent = Invitation.Create([Home, Away], Host, Later);

        Assert.True(Invitation.TryRead(sent.ToCode(), out var got));

        Assert.Equal([Home, Away], got.Places);
        Assert.False(got.IsServers);
        Assert.True(Invitation.TryRead(Invitation.Create([Home], Host, Later, isServers: true).ToCode(), out var servers) && servers.IsServers);
        Assert.Equal(Host, got.Host);
        Assert.True(got.HasSecret(sent.Secret));
        Assert.Equal(new DateTimeOffset(2026, 12, 26, 1, 2, 0, TimeSpan.Zero), got.Expires);
    }

    [Fact]
    public void A_code_survives_a_chat()
    {
        var code = Invitation.Create([Home], Host, Later).ToCode();

        Assert.True(Invitation.TryRead($"  `{code[..40]}\n{code[40..].ToUpperInvariant()}`.\r\n", out _));
        Assert.Matches("^phylum-[a-z2-9]{60,90}$", code);
    }

    [Fact]
    public void One_wrong_letter_is_noticed()
    {
        var code = Invitation.Create([Home], Host, Later).ToCode();
        for (var i = "phylum-".Length; i < code.Length; ++i)
        {
            var wrong = code[..i] + (code[i] == 'a' ? 'b' : 'a') + code[(i + 1)..];
            Assert.False(Invitation.TryRead(wrong, out _), wrong);
            Assert.False(Invitation.TryRead(code[..i], out _));
        }
    }

    [Theory]
    [InlineData(null)]
    [InlineData("")]
    [InlineData("phylum-")]
    [InlineData("phylum-a")]
    [InlineData("hello")]
    public void Anything_else_is_no_code(string? text) => Assert.False(Invitation.TryRead(text, out _));

    [Fact]
    public void Each_has_a_secret_of_its_own_that_stays_out_of_logs()
    {
        var one = Invitation.Create([Home], Host, Later);

        Assert.False(one.HasSecret(Invitation.Create([Home], Host, Later).Secret));
        Assert.False(one.HasSecret([]));
        Assert.Equal("(secret)", $"{one}");
    }

    [Fact]
    public void A_made_up_date_is_no_code_either()
    {
        const string letters = "abcdefghjkmnpqrstuvwxyz23456789";
        byte[] content = [1, 255, 255, 255, 255, .. new byte[10], .. Host.Value, 4, 1, 2, 3, 4, 0, 1];
        byte[] whole = [1, .. content, .. System.Security.Cryptography.SHA256.HashData(content)[..3]];
        var code = "";
        for (var number = new System.Numerics.BigInteger(whole, isUnsigned: true, isBigEndian: true); number > 0; number /= letters.Length)
        {
            code = letters[(int)(number % letters.Length)] + code;
        }

        Assert.False(Invitation.TryRead("phylum-" + code, out _));
    }
}
