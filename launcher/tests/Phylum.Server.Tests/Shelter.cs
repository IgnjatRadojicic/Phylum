using System.Globalization;
using System.Xml.Linq;
using Microsoft.Extensions.DependencyInjection;
using Microsoft.Extensions.Logging;
using Phylum.Fleets;
using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Domain.Profiles;
using Phylum.Launcher.Infrastructure;
using Phylum.Launcher.Infrastructure.Profiles;
using Phylum.Launcher.Linux;

namespace Phylum.Server.Tests;

/// <summary>A folder with saves, as the door and each fleet have one.</summary>
internal sealed class Shelter : IDisposable
{
    private readonly ServiceProvider _services;

    public Shelter(string folder, TimeProvider? clock = null, long pictures = 100_000_000, IWaitingChanges? changes = null) : this(new LauncherFolders(folder, Path.Combine(folder, "server"), folder), clock, pictures, changes)
    {
    }

    public Shelter(LauncherFolders folders, TimeProvider? clock = null, long pictures = 100_000_000, IWaitingChanges? changes = null)
    {
        Folders = folders;
        var services = new ServiceCollection();
        if (changes is not null)
        {
            services.AddSingleton(changes);
        }
        _services = services.AddLogging(log => log.AddProvider(Log)).AddSingleton(folders).AddSingleton(clock ?? TimeProvider.System).AddInfrastructure().AddLinux()
            .AddSingleton<LeftoverPictures>().AddSingleton(new PictureRoom(pictures)).AddSingleton<SaveVault>().BuildServiceProvider();
    }

    public LauncherFolders Folders { get; }

    public Lines Log { get; } = new();

    public ISaveStore Saves => _services.GetRequiredService<ISaveStore>();

    public LeftoverPictures Pictures => _services.GetRequiredService<LeftoverPictures>();

    public SaveVault Vault => _services.GetRequiredService<SaveVault>();

    public string PathOf(SaveKey save) => Path.Combine(Folders.Saves, save.Value + ".xml");

    /// <summary>As the game server writes them.</summary>
    public void Write(SaveKey save, string name = "Ana", long dna = 100, int id = 77, long level = 3, HeroLook? look = null, uint? version = null, int items = 0, int levels = 0)
    {
        Directory.CreateDirectory(Folders.Saves);
        new XElement("user", new XElement("name", name), new XElement("password", ""),
            new XElement("account", new XElement("dna", dna), new XElement("level", level), new XElement("xp", 335), new XElement("id", id), new XElement("chain_progression", levels)),
            new XElement("creatures", look is null && version is null ? null : new XElement("creature", new XElement("id", look?.Hero ?? 4), new XElement("version", version ?? look!.Number))),
            new XElement("parts", Enumerable.Range(0, items).Select(_ => new XElement("part", new XElement("level", 5))))).Save(PathOf(save));
        if (look is not null)
        {
            Directory.CreateDirectory(Folders.HeroPictures);
            File.WriteAllBytes(PictureOf(look, "large"), look.Large.ToArray());
            File.WriteAllBytes(PictureOf(look, "thumb"), look.Thumb.ToArray());
        }
    }

    public string PictureOf(HeroLook look, string size) => Path.Combine(Folders.HeroPictures, $"{look.Hero}_{look.Number}_{size}.png");

    /// <summary>As when the disk is full, or was put away.</summary>
    public void SavesAreClosed(bool isClosed) => File.SetUnixFileMode(Folders.Saves, UnixFileMode.UserRead | UnixFileMode.UserExecute | (isClosed ? 0 : UnixFileMode.UserWrite));

    /// <summary>A field of the account, or null if there is no save.</summary>
    public string? Read(SaveKey save, string field = "dna") => File.Exists(PathOf(save)) ? XElement.Load(PathOf(save)).Element("account")!.Element(field)?.Value : null;

    public static HeroLook Look(uint hero, byte content)
    {
        Assert.True(HeroLook.TryCreate(hero, Png(HeroLook.LargeSide), Png(HeroLook.ThumbSide), out var look));
        return look;

        // Begins and ends as one of that size does
        byte[] Png(int side) =>
        [
            0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0, 0, 0, 13, 0x49, 0x48, 0x44, 0x52, 0, 0, (byte)(side >> 8), (byte)side, 0, 0, (byte)(side >> 8), (byte)side,
            content, 0, 0, 0, 0, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82,
        ];
    }

    public void Dispose() => _services.Dispose();

    /// <summary>What was logged from a warning upwards.</summary>
    internal sealed class Lines : ILoggerProvider, ILogger
    {
        private readonly List<string> _lines = [];

        public IReadOnlyList<string> All
        {
            get
            {
                lock (_lines)
                {
                    return [.. _lines];
                }
            }
        }

        public ILogger CreateLogger(string categoryName) => this;

        public IDisposable? BeginScope<TState>(TState state) where TState : notnull => null;

        public bool IsEnabled(LogLevel logLevel) => logLevel >= LogLevel.Warning;

        public void Log<TState>(LogLevel logLevel, EventId eventId, TState state, Exception? exception, Func<TState, Exception?, string> formatter)
        {
            lock (_lines)
            {
                _lines.Add(string.Create(CultureInfo.InvariantCulture, $"{logLevel}: {formatter(state, exception)}"));
            }
        }

        public void Dispose()
        {
        }
    }
}
