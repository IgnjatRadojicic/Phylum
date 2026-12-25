using Phylum.Launcher.Desktop.Profiles;
using Phylum.Launcher.Desktop.Setup;
using Phylum.Launcher.Desktop.Updates;

namespace Phylum.Launcher.Desktop.Shell;

/// <summary>
/// Locks what must stay as it is while a server or the game needs it: the game's data, the profiles, the launcher
/// itself. The player's own game and friends can need it at the same time, so it opens again with the last one.
/// </summary>
internal sealed class InUse(SetupViewModel setup, ProfilesViewModel profiles, UpdatesViewModel updates)
{
    private int _users;

    /// <summary>For the window's thread only.</summary>
    public IDisposable Enter()
    {
        ++_users;
        Show();
        return new Use(this);
    }

    private void Leave()
    {
        --_users;
        Show();
    }

    private void Show() => setup.IsLocked = profiles.IsLocked = updates.IsLocked = _users > 0;

    private sealed class Use(InUse owner) : IDisposable
    {
        private bool _isOver;

        public void Dispose()
        {
            if (!_isOver)
            {
                _isOver = true;
                owner.Leave();
            }
        }
    }
}
