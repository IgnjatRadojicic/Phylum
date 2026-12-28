using System.IO.Compression;
using Microsoft.Extensions.Logging;
using Phylum.Launcher.Application.Games;
using Phylum.Launcher.Application.Logs;
using Phylum.Launcher.Application.Settings;
using Phylum.Launcher.Infrastructure.Logs;

namespace Phylum.Launcher.Infrastructure.Tests.Logs;

public sealed class LogTests : IDisposable
{
    private readonly TemporaryFolders _home = new();

    public void Dispose() => _home.Dispose();

    [Fact]
    public void The_launchers_log_does_not_grow_without_an_end()
    {
        using var logs = new FileLoggerProvider(_home.Folders) { Most = 10_000 };
        var log = logs.CreateLogger("Door");

        for (var i = 0; i < 2000; ++i)
        {
            log.Log(LogLevel.Information, default, i, null, (number, _) => $"A call from 203.0.113.{number % 250} ended, number {number}");
        }

        var files = Directory.GetFiles(_home.Folders.Logs, "launcher*.log").Select(path => new FileInfo(path)).ToList();
        Assert.Equal(2, files.Count);
        Assert.All(files, file => Assert.InRange(file.Length, 1, 10_200));
        logs.Dispose();
        Assert.Contains(files, file => File.ReadAllText(file.FullName).Contains("number 1999", StringComparison.Ordinal));
    }

    [Fact]
    public void Nothing_in_a_log_tells_who_the_player_is()
    {
        var clean = new LogScrubber("/home/mirelle", "mirelle", "MyHome").Clean("""
            Loading /home/mirelle/Games/x
            App path: Z:\home\mirelle\Games\Darkspore.exe
            Computer name: other.example.com
            User name: steamuser
            Welcome Mirelle on MYHOME
            	PASS = hunter2
            token = abc
            api.account.getAccount
            """);
        Assert.Equal("""
            Loading (home)/Games/x
            App path: Z:(home)\Games\Darkspore.exe
            Computer name: (removed)
            User name: (removed)
            Welcome (user) on (computer)
            	PASS = (removed)
            token = (removed)
            api.account.getAccount
            """, clean);
    }

    [Fact]
    public void Nothing_in_a_log_tells_where_somebody_is()
    {
        var clean = new LogScrubber("/home/mirelle", "mirelle", "MyHome").Clean("""
            12:30:45 Silver Gecko is in, from 84.112.9.31:50122
            A call from [2001:db8:7::1f]:4433 ended
            Listening on 127.0.0.1:3659 and 0.0.0.0, home 192.168.0.20, Darkspore 5.3.0.127
            std::vector of ::1
            ip:84.112.9.31, ::ffff:84.112.9.31
            "MAC": "da:41:27:d0:5f:f4", DA-41-27-D0-5F-F4
            "IP": 1416628511, "IP": 2887256579, "PORT": 3659
            """);
        Assert.Equal("""
            12:30:45 Silver Gecko is in, from (address):50122
            A call from [(address)]:4433 ended
            Listening on 127.0.0.1:3659 and 0.0.0.0, home 192.168.0.20, Darkspore 5.3.0.127
            std::vector of ::1
            ip:(address), (address):(address)
            "MAC": "(network card)", (network card)
            "IP": (address), "IP": 2887256579, "PORT": 3659
            """, clean);
    }

    [Fact]
    public void Words_that_only_contain_a_name_stay_whole()
    {
        var clean = new LogScrubber("/home/ana", "ana", "ist").Clean("ListType of Banana at IST, ana_1 and ist: /home/ana/x");
        Assert.Equal("ListType of Banana at (computer), (user)_1 and (computer): (home)/x", clean);
    }

    [Fact]
    public void A_name_in_the_older_encoding_of_Windows_is_found_too()
    {
        var older = System.Text.CodePagesEncodingProvider.Instance.GetEncoding(1250)!;
        byte[] log = [.. "Žika is in\n"u8, .. older.GetBytes("no file 'C:\\Users\\Živa Čolić\\x.lua'\n"), .. "Živa Čolić"u8];
        var clean = new LogScrubber(@"C:\Users\Živa Čolić", "Živa Čolić", "MyHome").Clean(LogText.Read(log, older));
        Assert.Equal("Žika is in\nno file '(home)\\x.lua'\n(user)", clean);
    }

    [Fact]
    public void A_long_name_of_the_computer_goes_as_a_whole()
    {
        var clean = new LogScrubber("/home/ana", "ana", "LIVING-ROOM-COM", "living-room-computer").Clean("At LIVING-ROOM-COM and living-room-computer.");
        Assert.Equal("At (computer) and (computer).", clean);
    }

    [Fact]
    public async Task The_pack_holds_the_logs_and_the_latest_crash_reports_only()
    {
        var game = Path.Combine(TemporaryFolders.AddGame(_home.Steam), "DarksporeBin");
        await _home.Get<GameService>().FindAsync();
        for (var k = 1; k <= 4; k++)
        {
            var report = Path.Combine(game, $"Exception Report {k}.txt");
            await File.WriteAllTextAsync(report, "crash");
            File.SetLastWriteTimeUtc(report, DateTime.UtcNow.AddDays(k));
        }
        await File.WriteAllTextAsync(Path.Combine(game, "Exception Report 4 minidump.mdmp"), "memory");
        _home.AddServerSave("someone@example.com", "Oskren");
        await File.WriteAllTextAsync(LogFile.StartNew(_home.Folders.Logs, "server"), "first");
        await File.WriteAllTextAsync(LogFile.StartNew(_home.Folders.Logs, "server"), "second");

        using var file = new MemoryStream();
        await _home.Get<ILogPack>().WriteAsync(file, CancellationToken.None);
        using var zip = new ZipArchive(file, ZipArchiveMode.Read);
        var names = zip.Entries.Select(e => e.Name).Except(["launcher.log"]).Order(StringComparer.Ordinal);
        Assert.Equal(["Exception Report 2.txt", "Exception Report 3.txt", "Exception Report 4.txt", "about.txt", "server.log", "server.previous.log"], names);
        Assert.Equal("second", await new StreamReader(zip.GetEntry("server.log")!.Open()).ReadToEndAsync());
    }

    [Fact]
    public async Task Settings_that_change_at_once_are_all_kept()
    {
        var store = _home.Get<ISettingsStore>();
        await Task.WhenAll(
            store.ChangeAsync(s => s with { GameFolder = "here" }, CancellationToken.None),
            store.ChangeAsync(s => s with { IsAnimated = false }, CancellationToken.None));
        Assert.Equal(new LauncherSettings("here", IsAnimated: false), await store.LoadAsync(CancellationToken.None));
    }
}
