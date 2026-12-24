using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Application.Profiles;

/// <summary>Thinks of a name for players who do not want to.</summary>
public interface INameSuggester
{
    ProfileName Suggest();
}
