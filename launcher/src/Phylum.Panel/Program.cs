using System.Globalization;
using System.Net;
using Microsoft.AspNetCore.Identity;
using Phylum.Panel;
using Phylum.Panel.Accounts;

var settings = new PanelSettings(
    Path.GetFullPath(Setting("PHYLUM_PANEL_DATA", "/var/lib/panel")),
    Path.GetFullPath(Setting("PHYLUM_PANEL_KEYS", "/var/lib/panel-keys")),
    Setting("PHYLUM_SWITCH", "/run/switch/switch.sock"),
    Setting("PHYLUM_DESK", "/run/desk/desk.sock"),
    IPAddress.Parse(Setting("PHYLUM_PANEL_ADDRESS", "127.0.0.1")),
    int.Parse(Setting("PHYLUM_PANEL_PORT", "42280"), CultureInfo.InvariantCulture),
    Environment.GetEnvironmentVariable("PHYLUM_PANEL_DOMAIN") is { Length: > 0 } domain ? domain.Trim().ToLowerInvariant() : null,
    int.Parse(Setting("PHYLUM_PANEL_WEB_PORT", "42281"), CultureInfo.InvariantCulture),
    Path.GetFullPath(Setting("PHYLUM_PICTURES", "/pictures")));

switch (args)
{
    case [] or ["run"]:
    {
        await using var app = await PanelApp.BuildAsync(settings);
        await using (var scope = app.Services.CreateAsyncScope())
        {
            if (await scope.ServiceProvider.GetRequiredService<NewAccounts>().IsAdminMissingAsync(CancellationToken.None))
            {
                app.Services.GetRequiredService<SetupCode>().Show();
            }
        }
        await app.RunAsync();
        return 0;
    }
    case ["forget", var name]:  // For whoever lost the password or the phone. Only somebody who has the computer can give this order
    {
        await using var app = await PanelApp.BuildAsync(settings);
        await using var scope = app.Services.CreateAsyncScope();
        var users = scope.ServiceProvider.GetRequiredService<UserManager<PanelUser>>();
        if (await users.FindByNameAsync(name) is not { } user || !(await users.DeleteAsync(user)).Succeeded)
        {
            Console.Error.WriteLine($"Nobody is called {name}.");
            return 1;
        }
        await scope.ServiceProvider.GetRequiredService<DiaryKeeper>().WriteAsync("The computer's owner", $"removed the account {name}");
        Console.WriteLine($"{name} can no longer sign in. If that was the admin, open the panel: it writes a new code for the first one into its log.");
        return 0;
    }
    default:
        Console.Error.WriteLine("phylum-panel [run]\nphylum-panel forget NAME    removes an account, for whoever lost the password or the phone");
        return 1;
}

static string Setting(string name, string usual) => Environment.GetEnvironmentVariable(name) is { Length: > 0 } value ? value : usual;
