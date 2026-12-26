using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Server;

/// <summary>
/// Who this server is. Its key is made at the first start and kept in <c>profiles.json</c>: by it a launcher knows the server
/// again. Whoever has that file can pass for this server.
/// </summary>
internal sealed class ServerIdentity(IProfileStore profiles, ServerOptions options)
{
    public async Task<Profile> GetAsync(CancellationToken cancellation)
    {
        var roster = await profiles.LoadAsync(cancellation);
        if (!ProfileName.TryCreate(options.Name, out var name))
        {
            throw new InvalidOperationException("The server's name was not checked.");
        }
        if (roster.Current is not { } me)
        {
            me = Profile.Create(name);
            roster.Add(me);
        }
        else if (me.Name.Value == name.Value)
        {
            return me;
        }
        else
        {
            me = roster.Rename(me.Id, name);
        }
        await profiles.SaveAsync(roster, cancellation);
        return me;
    }
}
