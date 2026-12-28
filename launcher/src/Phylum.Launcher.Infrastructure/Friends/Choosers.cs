using System.Net;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Infrastructure.Friends;

/// <summary>
/// The players who look at the list of fleets. They are nowhere yet, but each has a line open, so there is only room for so many. A few must
/// not be able to take all of it and keep everybody else out.
/// </summary>
internal sealed class Choosers(TimeProvider clock)
{
    internal const int Most = 64, MostFromOneHome = 8;

    /// <summary>How long a player may think. When all places are taken, whoever has had the short time goes first.</summary>
    internal static readonly TimeSpan Usual = TimeSpan.FromMinutes(5), WhenCrowded = TimeSpan.FromMinutes(1);

    private readonly Lock _gate = new();
    private readonly List<Chooser> _all = [];

    /// <returns>Null if there is no room. Else to be disposed of when they have chosen.</returns>
    public Chooser? TryBegin(SaveKey account, IPAddress from, CancellationToken stop)
    {
        var home = Homes.Of(from);
        lock (_gate)
        {
            // They have called again, so nobody looks at the first list any more
            foreach (var same in _all.Where(one => one.Account == account).ToList())
            {
                PutOut(same);
            }
            if (_all.Count(one => one.Home == home) >= MostFromOneHome)
            {
                return null;
            }
            if (_all.Count >= Most)
            {
                if (clock.GetUtcNow() - _all[0].Since < WhenCrowded)
                {
                    return null;
                }
                PutOut(_all[0]);
            }
            var chooser = new Chooser(this, account, home, clock.GetUtcNow(), stop);
            _all.Add(chooser);
            return chooser;
        }
    }

    private void PutOut(Chooser chooser)
    {
        _all.Remove(chooser);
        chooser.End();
    }

    internal sealed class Chooser : IDisposable
    {
        private readonly Choosers _choosers;
        private readonly CancellationTokenSource _time;

        internal Chooser(Choosers choosers, SaveKey account, string home, DateTimeOffset since, CancellationToken stop)
        {
            (_choosers, Account, Home, Since) = (choosers, account, home, since);
            _time = CancellationTokenSource.CreateLinkedTokenSource(stop);
            _time.CancelAfter(Usual);
            Token = _time.Token;
        }

        public SaveKey Account { get; }

        public string Home { get; }

        public DateTimeOffset Since { get; }

        /// <summary>Ends when they have to go.</summary>
        public CancellationToken Token { get; }

        internal void End() => _ = _time.CancelAsync();  // Not here and now: what hears of it may come back to us

        public void Dispose()
        {
            lock (_choosers._gate)
            {
                _choosers._all.Remove(this);
            }
            _time.Dispose();
        }
    }
}
