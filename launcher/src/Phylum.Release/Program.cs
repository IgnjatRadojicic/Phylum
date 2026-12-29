using System.ComponentModel;
using System.Security.Cryptography;
using Phylum.Launcher.Infrastructure.Updates;
using Phylum.Release;
using Velopack;

const string Help = """
    phylum-release new-keys SPARE_FOLDER     makes the daily key and the spare, once. SPARE_FOLDER is on a stick that you keep elsewhere
    phylum-release publish VERSION           checks the draft of that version, signs it with the daily key and publishes it
    phylum-release publish VERSION --key FILE    the same with another key, such as the spare
    phylum-release check VERSION             only the checks

    Start it in the folder "launcher". The daily key is in ~/.config/phylum-release/daily.pem.
    """;

const string Repository = "IgnjatRadojicic/Phylum", PublicKeys = "src/Phylum.Launcher.Infrastructure/Updates/Keys";

var daily = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData), "phylum-release", "daily.pem");
using var stop = new CancellationTokenSource();
Console.CancelKeyPress += (_, press) => (press.Cancel, _) = (true, stop.CancelAsync());
try
{
    switch (args)
    {
        case ["new-keys", var spare]:
            NewKeys(spare);
            return 0;
        case ["publish", var version]:
            return await ReleaseAsync(version, daily);
        case ["publish", var version, "--key", var file]:
            return await ReleaseAsync(version, file);
        case ["check", var version]:
            return await ReleaseAsync(version, null);
        default:
            Console.WriteLine(Help);
            return args is ["help" or "--help"] ? 0 : 1;
    }
}
catch (Exception fault) when (fault is ReleaseException or IOException or UnauthorizedAccessException or CryptographicException or ArgumentException or Win32Exception)
{
    Console.Error.WriteLine(fault is CryptographicException ? "That is not the password of this key." : fault.Message);
    Console.Error.WriteLine("Nothing was published.");
    return 1;
}
catch (OperationCanceledException)
{
    return 1;
}

void NewKeys(string folder)
{
    var spare = Path.Combine(Path.GetFullPath(folder), "phylum-spare.pem");
    if (!Directory.Exists(PublicKeys))
    {
        throw new ReleaseException($"There is no {PublicKeys} here. Start this in the folder \"launcher\".");
    }
    if (!Directory.Exists(folder))
    {
        throw new ReleaseException($"There is no folder {folder}. Is the stick plugged in?");
    }
    if (File.Exists(daily) || File.Exists(spare) || Directory.EnumerateFiles(PublicKeys, "*.pem").Any())
    {
        throw new ReleaseException($"There are keys already, in {daily}, {spare} or {PublicKeys}. They are never written over: launchers may trust them.");
    }
    foreach (var (name, file) in new[] { ("daily", daily), ("spare", spare) })
    {
        Console.WriteLine($"The {name} key goes to {file}");
        File.WriteAllText(Path.Combine(PublicKeys, name + ".pem"), KeyFile.Create(file, NewPassword(name)) + "\n");
    }
    Console.WriteLine($"""

        Done. The public halves are in {PublicKeys}. Commit them: they are no secret, and launchers know your signature by them.
        Now take the stick out and keep it somewhere else than this computer. Write both passwords down where you keep others.
        """);
}

async Task<int> ReleaseAsync(string text, string? keyFile)
{
    if (!SemanticVersion.TryParse(text, out var version))
    {
        throw new ReleaseException($"{text} is no version, such as 0.1.14.");
    }
    if (keyFile is not null && !File.Exists(keyFile))
    {
        throw new ReleaseException($"There is no key at {keyFile}. \"new-keys\" makes them, once.");
    }
    var (github, tag, folder) = (new Github(Repository), "v" + version, Directory.CreateTempSubdirectory("phylum-release-").FullName);
    try
    {
        var release = await github.FindAsync(tag, stop.Token);
        if (keyFile is not null && !release.IsDraft)
        {
            throw new ReleaseException($"{version} is public already.");
        }
        Console.WriteLine($"Phylum {version}\n  built from  {release.Commit}\n              {await github.TellAsync(release.Commit, stop.Token)}");
        Console.WriteLine("  Downloading what GitHub has");
        await github.DownloadAsync(tag, folder, stop.Token);
        var draft = new Draft(folder, version);
        var files = await draft.CheckAsync(stop.Token);
        Console.WriteLine($"  {files.Count} files are as the lists say");
        var installers = Directory.GetFiles(folder).Where(file => file.EndsWith("Setup.exe", StringComparison.Ordinal) || file.EndsWith(".AppImage", StringComparison.Ordinal) || file.EndsWith(".zip", StringComparison.Ordinal));
        foreach (var file in files.Concat(installers))
        {
            await github.ProveAsync(file, release.Commit, stop.Token);
            Console.WriteLine($"  {Path.GetFileName(file)} was built by GitHub from this commit");
        }
        if (keyFile is null)
        {
            return 0;
        }
        Console.Write($"\nIs this what you want every player to get? Type {version} to publish it: ");
        if (Console.ReadLine()?.Trim() != version.ToString())
        {
            Console.WriteLine("Nothing was published.");
            return 1;
        }
        using var key = KeyFile.Open(keyFile, Ask("Password of the key: "));
        await github.UploadAsync(tag, draft.Sign(key, UpdateKeys.All), stop.Token);
        await github.PublishAsync(tag, stop.Token);
        Console.WriteLine($"{version} is signed and public.");
        return 0;
    }
    finally
    {
        Directory.Delete(folder, recursive: true);
    }
}

static string NewPassword(string name)
{
    while (true)
    {
        var password = Ask($"A new password for the {name} key, {KeyFile.ShortestPassword} letters or more: ");
        if (password.Length < KeyFile.ShortestPassword)
        {
            Console.WriteLine("That is too short.");
        }
        else if (Ask("The same again: ") == password)
        {
            return password;
        }
        else
        {
            Console.WriteLine("Those were two different ones.");
        }
    }
}

// Shows nothing of what is typed
static string Ask(string question)
{
    if (Console.IsInputRedirected)
    {
        throw new ReleaseException("A password can only be typed in, in a terminal of your own.");
    }
    Console.Write(question);
    var typed = new System.Text.StringBuilder();
    while (Console.ReadKey(intercept: true) is { Key: not ConsoleKey.Enter } press)
    {
        if (press.Key == ConsoleKey.Backspace && typed.Length > 0)
        {
            --typed.Length;
        }
        else if (!char.IsControl(press.KeyChar))
        {
            typed.Append(press.KeyChar);
        }
    }
    Console.WriteLine();
    return typed.ToString();
}
