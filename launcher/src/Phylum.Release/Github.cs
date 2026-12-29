using System.Diagnostics;
using System.Text.Json;

namespace Phylum.Release;

/// <param name="Commit">What the files were built from, as the release says.</param>
internal sealed record DraftInfo(bool IsDraft, string Commit);

/// <summary>Everything that goes to GitHub, through its own program "gh". That one is signed in already, so no password of GitHub's comes by here.</summary>
internal sealed class Github(string repository)
{
    /// <summary>Where a change can do the most: what builds the files, what checks the updates, and this program.</summary>
    private static readonly string[] Delicate = [":/.github", ":/launcher/src/Phylum.Release", ":/launcher/src/Phylum.Launcher.Infrastructure/Updates", ":/launcher/pack.sh", ":/launcher/quic.sh", ":/launcher/dotnet-tools.json", ":/darkspore_server/cmake"];

    private const string Workflow = ".github/workflows/release.yml", Branch = "refs/heads/main";

    public async Task<DraftInfo> FindAsync(string tag, CancellationToken cancellation)
    {
        using var answer = JsonDocument.Parse(await RunAsync(["release", "view", tag, "--repo", repository, "--json", "isDraft,targetCommitish"], cancellation));
        return new DraftInfo(answer.RootElement.GetProperty("isDraft").GetBoolean(), answer.RootElement.GetProperty("targetCommitish").GetString() ?? "");
    }

    /// <summary>From the code on this computer, and not from what GitHub says about it.</summary>
    /// <param name="since">The commit that was signed last. Null: there was none.</param>
    /// <returns>All commits since then, and the delicate files among what they changed.</returns>
    /// <exception cref="ReleaseException">This computer does not have the commit.</exception>
    public static async Task<(string Commits, string Delicate)> CompareAsync(string? since, string commit, CancellationToken cancellation)
    {
        try
        {
            await RunAsync("git", ["merge-base", "--is-ancestor", commit, "HEAD"], cancellation);
        }
        catch (ReleaseException)
        {
            throw new ReleaseException($"The code in this folder does not have {commit}. Get it with \"git pull\", look at what is new, and start again.");
        }
        var range = since is null ? commit : $"{since}..{commit}";
        return (await RunAsync("git", ["log", "--format=%h  %as  %an  %s", since is null ? "--max-count=20" : "--max-count=1000", range], cancellation),
            since is null ? "" : await RunAsync("git", ["diff", "--stat=120", range, "--", .. Delicate], cancellation));
    }

    public Task DownloadAsync(string tag, string folder, CancellationToken cancellation) =>
        RunAsync(["release", "download", tag, "--repo", repository, "--dir", folder], cancellation);

    /// <summary>GitHub keeps a proof, signed by itself, of what built a file. Somebody who only put another file into the draft has none.</summary>
    public Task ProveAsync(string file, string commit, CancellationToken cancellation) =>
        RunAsync(["attestation", "verify", file, "--repo", repository, "--signer-workflow", $"{repository}/{Workflow}", "--source-ref", Branch, "--source-digest", commit, "--deny-self-hosted-runners"], cancellation);

    public Task UploadAsync(string tag, IEnumerable<string> files, CancellationToken cancellation) =>
        RunAsync(["release", "upload", tag, .. files, "--repo", repository, "--clobber"], cancellation);

    public Task PublishAsync(string tag, CancellationToken cancellation) =>
        RunAsync(["release", "edit", tag, "--repo", repository, "--draft=false", "--latest"], cancellation);

    private static Task<string> RunAsync(IReadOnlyList<string> words, CancellationToken cancellation) => RunAsync("gh", words, cancellation);

    private static async Task<string> RunAsync(string which, IReadOnlyList<string> words, CancellationToken cancellation)
    {
        var start = new ProcessStartInfo(which) { RedirectStandardOutput = true, RedirectStandardError = true };
        foreach (var word in words)
        {
            start.ArgumentList.Add(word);
        }
        using var program = Process.Start(start) ?? throw new ReleaseException($"{which} does not start.");
        var (said, wrong) = (program.StandardOutput.ReadToEndAsync(cancellation), program.StandardError.ReadToEndAsync(cancellation));
        await program.WaitForExitAsync(cancellation);
        return program.ExitCode == 0 ? (await said).Trim() : throw new ReleaseException($"{which} {words[0]} {words[1]} did not work: {(await wrong).Trim()}");
    }
}
