using System.Diagnostics;
using System.Text.Json;

namespace Phylum.Release;

/// <param name="Commit">What the files were built from, as the release says.</param>
internal sealed record DraftInfo(bool IsDraft, string Commit);

/// <summary>Everything that goes to GitHub, through its own program "gh". That one is signed in already, so no password of GitHub's comes by here.</summary>
internal sealed class Github(string repository)
{
    private const string Workflow = ".github/workflows/release.yml", Branch = "refs/heads/main";

    public async Task<DraftInfo> FindAsync(string tag, CancellationToken cancellation)
    {
        using var answer = JsonDocument.Parse(await RunAsync(["release", "view", tag, "--repo", repository, "--json", "isDraft,targetCommitish"], cancellation));
        return new DraftInfo(answer.RootElement.GetProperty("isDraft").GetBoolean(), answer.RootElement.GetProperty("targetCommitish").GetString() ?? "");
    }

    public Task<string> TellAsync(string commit, CancellationToken cancellation) =>
        RunAsync(["api", $"repos/{repository}/commits/{commit}", "--jq", """.commit.committer.date + "  " + .commit.author.name + "  " + (.commit.message | split("\n")[0])"""], cancellation);

    public Task DownloadAsync(string tag, string folder, CancellationToken cancellation) =>
        RunAsync(["release", "download", tag, "--repo", repository, "--dir", folder], cancellation);

    /// <summary>GitHub keeps a proof, signed by itself, of what built a file. Somebody who only put another file into the draft has none.</summary>
    public Task ProveAsync(string file, string commit, CancellationToken cancellation) =>
        RunAsync(["attestation", "verify", file, "--repo", repository, "--signer-workflow", $"{repository}/{Workflow}", "--source-ref", Branch, "--source-digest", commit, "--deny-self-hosted-runners"], cancellation);

    public Task UploadAsync(string tag, IEnumerable<string> files, CancellationToken cancellation) =>
        RunAsync(["release", "upload", tag, .. files, "--repo", repository, "--clobber"], cancellation);

    public Task PublishAsync(string tag, CancellationToken cancellation) =>
        RunAsync(["release", "edit", tag, "--repo", repository, "--draft=false", "--latest"], cancellation);

    private static async Task<string> RunAsync(IReadOnlyList<string> words, CancellationToken cancellation)
    {
        var start = new ProcessStartInfo("gh") { RedirectStandardOutput = true, RedirectStandardError = true };
        foreach (var word in words)
        {
            start.ArgumentList.Add(word);
        }
        using var program = Process.Start(start) ?? throw new ReleaseException("gh does not start.");
        var (said, wrong) = (program.StandardOutput.ReadToEndAsync(cancellation), program.StandardError.ReadToEndAsync(cancellation));
        await program.WaitForExitAsync(cancellation);
        return program.ExitCode == 0 ? (await said).Trim() : throw new ReleaseException($"gh {words[0]} {words[1]} did not work: {(await wrong).Trim()}");
    }
}
