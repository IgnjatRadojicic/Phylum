using System.Security.Cryptography;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Domain.Tests.Profiles;

public class ProfileKeyTests
{
    [Fact]
    public void Survives_being_stored()
    {
        var key = ProfileKey.New();
        Assert.True(ProfileKey.TryRead(key.ToArray(), out var same));
        Assert.True(key.Matches(same));
        Assert.Equal(key.ToArray(), same.ToArray());
        Assert.False(key.Matches(ProfileKey.New()));
    }

    [Fact]
    public void Never_prints_itself() => Assert.Equal("(secret)", ProfileKey.New().ToString());

    [Fact]
    public void Refuses_what_is_no_key_of_ours()
    {
        using var stronger = ECDsa.Create(ECCurve.NamedCurves.nistP384);
        Assert.False(ProfileKey.TryRead([], out _));
        Assert.False(ProfileKey.TryRead([1, 2, 3], out _));
        Assert.False(ProfileKey.TryRead([.. ProfileKey.New().ToArray(), 0], out _));
        Assert.False(ProfileKey.TryRead(ProfileKey.New().PublicKey.Span, out _));
        Assert.False(ProfileKey.TryRead(stronger.ExportPkcs8PrivateKey(), out _));
    }

    [Fact]
    public void The_public_key_checks_what_the_private_one_signed()
    {
        var key = ProfileKey.New();
        byte[] challenge = [1, 2, 3];
        using var own = ECDsa.Create();
        own.ImportPkcs8PrivateKey(key.ToArray(), out _);
        using var others = ECDsa.Create();
        others.ImportSubjectPublicKeyInfo(key.PublicKey.Span, out _);
        Assert.True(others.VerifyData(challenge, own.SignData(challenge, HashAlgorithmName.SHA256), HashAlgorithmName.SHA256));
    }

    [Theory]
    [InlineData("someone@example.com", true)]
    [InlineData("../../etc/passwd", false)]
    [InlineData("a\\b", false)]
    [InlineData("..", false)]
    [InlineData("", false)]
    public void A_save_never_leads_out_of_its_folder(string text, bool isValid) =>
        Assert.Equal(isValid, SaveKey.TryCreate(text, out _));
}
