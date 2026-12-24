namespace Phylum.Launcher.Domain.Profiles;

/// <summary>Tells profiles apart. The player never sees it, and it stays the same when a profile is renamed or moved.</summary>
public readonly record struct ProfileId(Guid Value)
{
    public static ProfileId New() => new(Guid.NewGuid());

    public override string ToString() => Value.ToString("N");
}
