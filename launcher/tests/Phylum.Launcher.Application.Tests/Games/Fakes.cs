using Phylum.Launcher.Application.Games;
using Phylum.Launcher.Application.Settings;
using Phylum.Launcher.Domain.Games;

namespace Phylum.Launcher.Application.Tests.Games;

internal sealed class MemorySettingsStore : ISettingsStore
{
    public LauncherSettings Settings { get; set; } = new();

    public Task<LauncherSettings> LoadAsync(CancellationToken cancellation) => Task.FromResult(Settings);

    public Task ChangeAsync(Func<LauncherSettings, LauncherSettings> change, CancellationToken cancellation)
    {
        Settings = change(Settings);
        return Task.CompletedTask;
    }
}

internal sealed class MemoryGameFolders : IGameFolders
{
    public List<string> Suggested { get; } = [];

    /// <summary>The folders that hold a game.</summary>
    public HashSet<string> Games { get; } = [];

    public Task<IReadOnlyList<string>> SuggestAsync(CancellationToken cancellation) => Task.FromResult<IReadOnlyList<string>>(Suggested);

    public Task<GameInstallation?> ReadAsync(string folder, CancellationToken cancellation) =>
        Task.FromResult(Games.Contains(folder) ? new GameInstallation(folder, "5.3.0.103") : null);
}
