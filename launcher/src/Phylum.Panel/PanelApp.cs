using System.Globalization;
using System.Net;
using Microsoft.AspNetCore.Authorization;
using Microsoft.AspNetCore.DataProtection;
using Microsoft.AspNetCore.HostFiltering;
using Microsoft.AspNetCore.Identity;
using Microsoft.EntityFrameworkCore;
using Phylum.Panel.Accounts;
using Phylum.Panel.Server;
using Phylum.Switch;

namespace Phylum.Panel;

/// <param name="Data">The panel's own folder: who may sign in, and the diary.</param>
/// <param name="Port">Docker opens it on this computer alone, never to the network.</param>
internal sealed record PanelSettings(string Data, string SwitchPlace, IPAddress Address, int Port);

internal static class PanelApp
{
    /// <summary>Signed in with the password and the phone, not only with the first.</summary>
    private const string Method = "amr", BothSteps = "mfa";

    public static async Task<WebApplication> BuildAsync(PanelSettings settings)
    {
        Directory.CreateDirectory(settings.Data);
        var builder = WebApplication.CreateBuilder(new WebApplicationOptions { ContentRootPath = AppContext.BaseDirectory, ApplicationName = typeof(PanelApp).Assembly.GetName().Name });
        builder.Configuration.Sources.Clear();  // Nothing from the environment decides who gets in
        builder.Logging.ClearProviders().AddSimpleConsole(line => (line.SingleLine, line.TimestampFormat) = (true, "HH:mm:ss "))
            .AddFilter("Microsoft", LogLevel.Warning).AddFilter("Microsoft.AspNetCore.DataProtection", LogLevel.Error);
        builder.WebHost.ConfigureKestrel(server =>
        {
            server.AddServerHeader = false;
            server.Limits.MaxRequestBodySize = 64 * 1024;
            server.Listen(settings.Address, settings.Port);
        });

        var services = builder.Services;
        services.AddSingleton(TimeProvider.System).AddSingleton(new SwitchLine(settings.SwitchPlace)).AddSingleton<Watch>().AddHostedService(all => all.GetRequiredService<Watch>());
        services.AddSingleton<SetupCode>().AddSingleton<PhoneCode>().AddScoped<DiaryKeeper>();
        services.AddDbContext<PanelDb>(db => db.UseSqlite($"Data Source={Path.Combine(settings.Data, "panel.db")}"));
        services.AddDataProtection().SetApplicationName("Phylum.Panel").PersistKeysToFileSystem(new DirectoryInfo(Path.Combine(settings.Data, "keys")));

        services.AddIdentityCore<PanelUser>(identity =>
        {
            identity.Password.RequiredLength = 12;  // Length is what counts. Rules about signs only lead to "Password1!"
            (identity.Password.RequireDigit, identity.Password.RequireLowercase, identity.Password.RequireUppercase, identity.Password.RequireNonAlphanumeric) = (false, false, false, false);
            identity.Password.RequiredUniqueChars = 5;
            identity.User.AllowedUserNameCharacters = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 -_.";
            identity.Lockout.MaxFailedAccessAttempts = 5;
            identity.Lockout.DefaultLockoutTimeSpan = TimeSpan.FromMinutes(5);
        }).AddEntityFrameworkStores<PanelDb>().AddSignInManager().AddDefaultTokenProviders();
        services.Configure<PasswordHasherOptions>(hashing => hashing.IterationCount = 600_000);  // What OWASP asks for with SHA-512 and more
        services.Configure<SecurityStampValidatorOptions>(stamp => stamp.ValidationInterval = TimeSpan.FromMinutes(1));  // So long somebody who was removed is still in

        services.AddAuthentication(IdentityConstants.ApplicationScheme).AddIdentityCookies(cookies =>
        {
            cookies.ApplicationCookie!.Configure(cookie =>
            {
                Harden(cookie.Cookie, "phylum-panel");
                (cookie.LoginPath, cookie.AccessDeniedPath) = ("/signin", "/signin");
                (cookie.ExpireTimeSpan, cookie.SlidingExpiration) = (TimeSpan.FromHours(12), true);
            });
            cookies.TwoFactorUserIdCookie!.Configure(cookie => Harden(cookie.Cookie, "phylum-panel-half"));
        });
        services.AddAuthorizationBuilder().SetFallbackPolicy(new AuthorizationPolicyBuilder().RequireAuthenticatedUser().RequireClaim(Method, BothSteps).Build());
        services.AddAntiforgery(form => Harden(form.Cookie, "phylum-panel-form"));
        services.AddRazorPages();
        // Otherwise a page elsewhere could have its own name lead to 127.0.0.1, and would then be one of ours for the browser
        services.Configure<HostFilteringOptions>(hosts => (hosts.AllowedHosts, hosts.AllowEmptyHosts) = (["localhost", "127.0.0.1", "[::1]"], false));

        var app = builder.Build();
        app.UseHostFiltering();
        app.Use(async (context, next) =>
        {
            var head = context.Response.Headers;
            head.ContentSecurityPolicy = "default-src 'none'; script-src 'self'; style-src 'self'; font-src 'self'; img-src 'self' data:; connect-src 'self'; form-action 'self'; base-uri 'none'; frame-ancestors 'none'";
            head.XContentTypeOptions = "nosniff";
            head["Referrer-Policy"] = "no-referrer";
            head.CacheControl = "no-store";
            await next(context);
        });
        app.UseExceptionHandler("/problem");
        app.UseStaticFiles();
        app.UseRouting();
        app.UseAuthentication();
        app.UseAuthorization();
        app.MapRazorPages();
        app.MapGet("/live/status", async (SwitchLine line, CancellationToken cancellation) => await line.StatusAsync(cancellation) is { } status ? Results.Json(status, SwitchJson.Default.SwitchStatus) : Results.StatusCode(StatusCodes.Status503ServiceUnavailable));
        app.MapGet("/live/log/{service}", async (string service, string? after, SwitchLine line, CancellationToken cancellation) => await line.LogAsync(service, after, cancellation) is { } part ? Results.Json(part, SwitchJson.Default.LogPart) : Results.NotFound());
        app.MapGet("/live/hour", (Watch watch) => watch.LastHour);

        await using var scope = app.Services.CreateAsyncScope();
        await scope.ServiceProvider.GetRequiredService<PanelDb>().Database.MigrateAsync();
        return app;
    }

    /// <summary>No "secure": the way from the browser to here does not leave the computer, and there is no certificate for that.</summary>
    private static void Harden(CookieBuilder cookie, string name) =>
        (cookie.Name, cookie.HttpOnly, cookie.SameSite, cookie.SecurePolicy) = (name, true, SameSiteMode.Strict, CookieSecurePolicy.SameAsRequest);

    /// <summary>For the pages.</summary>
    public static string Ago(DateTime then, DateTime now) => (now - then) switch
    {
        { TotalMinutes: < 1 } => "just now",
        { TotalHours: < 1 } time => string.Create(CultureInfo.InvariantCulture, $"{(int)time.TotalMinutes} min ago"),
        { TotalDays: < 1 } time => string.Create(CultureInfo.InvariantCulture, $"{(int)time.TotalHours} h ago"),
        var time => string.Create(CultureInfo.InvariantCulture, $"{(int)time.TotalDays} days ago"),
    };
}
