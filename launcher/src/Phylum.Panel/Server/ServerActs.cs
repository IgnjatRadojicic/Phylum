using System.Globalization;
using Microsoft.EntityFrameworkCore;
using Phylum.Panel.Accounts;
using Phylum.Switch;

namespace Phylum.Panel.Server;

/// <summary>Turns the server on and off, with as many fleets as the host wants. compose.yaml says how many there can be, and this how many of them run.</summary>
internal sealed class ServerActs(SwitchLine line, PanelDb db)
{
    private const string OptionName = "Fleets";

    /// <returns>Null: all that there are.</returns>
    public async Task<int?> FleetsAsync(CancellationToken cancellation) =>
        await db.Options.AsNoTracking().FirstOrDefaultAsync(option => option.Name == OptionName, cancellation) is { } stored && int.TryParse(stored.Value, NumberStyles.None, CultureInfo.InvariantCulture, out var count) && count > 0 ? count : null;

    /// <summary>It counts from the next start or restart.</summary>
    public async Task SetFleetsAsync(int count, CancellationToken cancellation)
    {
        var option = await db.Options.FindAsync([OptionName], cancellation);
        if (option is null)
        {
            db.Options.Add(option = new PanelOption { Name = OptionName, Value = "" });
        }
        option.Value = count.ToString(CultureInfo.InvariantCulture);
        await db.SaveChangesAsync(cancellation);
    }

    /// <returns>False if the switch is still busy, or does not answer.</returns>
    public async Task<bool> DoAsync(SwitchAct act, CancellationToken cancellation) => await line.DoAsync(act, await FleetsAsync(cancellation));
}
