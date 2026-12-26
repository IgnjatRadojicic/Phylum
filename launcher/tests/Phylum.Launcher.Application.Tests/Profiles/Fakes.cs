using Phylum.Launcher.Application.Common;
using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Domain.Campaign;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Application.Tests.Profiles;

/// <summary>Hands out a fresh roster each time, as a file would, so that a forgotten save shows.</summary>
internal sealed class MemoryProfileStore : IProfileStore
{
    private Profile[] _profiles = [];
    private ProfileId? _current;

    public bool Fails { get; set; }

    public Task<ProfileRoster> LoadAsync(CancellationToken cancellation) => Task.FromResult(new ProfileRoster(_profiles, _current));

    public Task SaveAsync(ProfileRoster roster, CancellationToken cancellation)
    {
        if (Fails)
        {
            throw new IOException("The disk is full.");
        }
        (_profiles, _current) = ([.. roster.Profiles], roster.Current?.Id);
        return Task.CompletedTask;
    }
}

internal sealed class MemorySaveStore : ISaveStore
{
    public Dictionary<SaveKey, (string Player, byte[] Content)> Saves { get; } = [];

    public Task<IReadOnlyList<SaveSummary>> ListAsync(CancellationToken cancellation) =>
        Task.FromResult<IReadOnlyList<SaveSummary>>([.. Saves.Select(s => new SaveSummary(s.Key, s.Value.Player, new CampaignProgress(false, 0)))]);

    public Task<byte[]?> ReadAsync(SaveKey save, CancellationToken cancellation) =>
        Task.FromResult(Saves.TryGetValue(save, out var found) ? found.Content : null);

    public Task WriteAsync(SaveKey save, byte[] content, CancellationToken cancellation)
    {
        Saves[save] = ("", content);
        return Task.CompletedTask;
    }

    /// <summary>What export finds and import has stored.</summary>
    public IReadOnlyList<HeroLook> Looks { get; set; } = [];

    public Task<IReadOnlyList<HeroLook>> ReadLooksAsync(byte[] save, CancellationToken cancellation) => Task.FromResult(Looks);

    public Task<byte[]> TakeLooksAsync(byte[] save, IReadOnlyList<HeroLook> looks, CancellationToken cancellation)
    {
        Looks = looks;
        return Task.FromResult(save);
    }

    public Task<byte[]> NumberLooksAsync(byte[] save, CancellationToken cancellation) => Task.FromResult(save);

    public Task KeepLookAsync(HeroLook look, CancellationToken cancellation) => Task.CompletedTask;

    public bool HasLook(HeroLookId look) => false;

    public IReadOnlyList<HeroLookId> LooksOf(byte[] save) => [];

    public Task<HeroLook?> ReadLookAsync(HeroLookId look, CancellationToken cancellation) => Task.FromResult<HeroLook?>(null);

    public List<byte[]> Copies { get; } = [];

    public Task KeepCopyAsync(SaveKey save, CancellationToken cancellation)
    {
        if (Saves.TryGetValue(save, out var now))
        {
            Copies.Add(now.Content);
        }
        return Task.CompletedTask;
    }

    public bool IsInUse { get; set; }

    public Task<IDisposable?> HoldAsync(CancellationToken cancellation) => Task.FromResult<IDisposable?>(IsInUse ? null : new MemoryStream());

    public Task DeleteAsync(SaveKey save, CancellationToken cancellation)
    {
        Saves.Remove(save);
        return Task.CompletedTask;
    }
}

/// <summary>Remembers what was written instead of making a file of it.</summary>
internal sealed class MemoryProfileFile : IProfileFile
{
    public ExportedProfile? Content { get; set; }

    public Task WriteAsync(Stream target, ExportedProfile profile, string? password, CancellationToken cancellation)
    {
        Content = profile;
        return Task.CompletedTask;
    }

    public Task<Result<ExportedProfile, ProfileError>> ReadAsync(Stream source, string? password, CancellationToken cancellation) =>
        Task.FromResult<Result<ExportedProfile, ProfileError>>(Content is { } profile ? profile : ProfileError.UnreadableFile);
}

internal sealed class FixedName(string name) : INameSuggester
{
    public ProfileName Suggest() => ProfileName.TryCreate(name, out var valid) ? valid : throw new ArgumentException(name);
}
