using System.Globalization;

namespace Phylum.Panel.Server;

/// <summary>When the server restarts by itself: each day at the same time of the host's own clock.</summary>
/// <param name="Time">Such as "04:30".</param>
/// <param name="Zone">Such as "Europe/Belgrade", as the host's browser says it. In summer and winter the time stays the same.</param>
/// <param name="Warns">Whether everybody hears of it in the chat before.</param>
internal sealed record RestartPlan(bool IsOn, string Time, string Zone, bool Warns)
{
    private const string TimeForm = "HH:mm";

    public static RestartPlan Usual { get; } = new(false, "05:00", "UTC", true);

    public bool IsValid => TimeOnly.TryParseExact(Time, TimeForm, CultureInfo.InvariantCulture, DateTimeStyles.None, out _) && TimeZoneInfo.TryFindSystemTimeZoneById(Zone ?? "", out _);

    /// <summary>The next time after this moment.</summary>
    public DateTimeOffset NextAfter(DateTimeOffset now)
    {
        var zone = TimeZoneInfo.FindSystemTimeZoneById(Zone);
        var time = TimeOnly.ParseExact(Time, TimeForm, CultureInfo.InvariantCulture);
        for (var day = DateOnly.FromDateTime(TimeZoneInfo.ConvertTime(now, zone).DateTime); ; day = day.AddDays(1))
        {
            var there = day.ToDateTime(time);
            if (zone.IsInvalidTime(there))
            {
                there = there.AddHours(1);  // The hour that spring leaves out
            }
            var next = new DateTimeOffset(there, zone.GetUtcOffset(there));
            if (next > now)
            {
                return next.ToUniversalTime();
            }
        }
    }
}
