using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Server;

/// <summary>The settings in <c>appsettings.json</c>, in the server's data folder.</summary>
internal sealed class ServerOptions
{
    /// <summary>What the server calls itself. Its key, not this, is what a launcher knows it by.</summary>
    public string Name { get; set; } = "Phylum Server";

    public int Guests { get; set; } = 16;

    /// <summary>The UDP port that players come in by. The firewall has to let it through.</summary>
    public int Port { get; set; } = 42200;

    /// <summary>The server's address or domain, for the codes. Without it, a public server is asked what the internet sees.</summary>
    public string? Address { get; set; }

    public TimeSpan BackupEvery { get; set; } = TimeSpan.FromDays(1);

    public int BackupsKept { get; set; } = 14;

    /// <returns>What is wrong, in words for the one who wrote the file.</returns>
    public IEnumerable<string> Problems()
    {
        if (!ProfileName.TryCreate(Name, out _))
        {
            yield return $"Name: 1 to {ProfileName.MaxLength} letters, digits, spaces, '-' or '_'.";
        }
        if (Guests is < 1 or > ServerSize.Most)
        {
            yield return $"Guests: 1 to {ServerSize.Most}.";
        }
        if (Port is < 1024 or > ushort.MaxValue)
        {
            yield return $"Port: 1024 to {ushort.MaxValue}.";
        }
        if (BackupEvery < TimeSpan.FromMinutes(10))
        {
            yield return "BackupEvery: ten minutes at least, such as \"1.00:00:00\" for a day.";
        }
        if (BackupsKept < 1)
        {
            yield return "BackupsKept: 1 at least.";
        }
    }
}
