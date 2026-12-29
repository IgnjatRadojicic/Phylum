using System.Net;
using System.Security.Claims;
using Microsoft.AspNetCore.Authentication;
using Microsoft.AspNetCore.Authentication.Cookies;
using Microsoft.AspNetCore.Authorization;
using Microsoft.AspNetCore.DataProtection;
using Microsoft.AspNetCore.Identity;
using Microsoft.EntityFrameworkCore;
using Phylum.Panel.Accounts;
using Phylum.Panel.Api;
using Phylum.Panel.Server;
using Phylum.Panel.Web;
using Phylum.Server;

namespace Phylum.Panel;

/// <param name="Data">The panel's own folder: who may sign in, and the diary.</param>
/// <param name="Keys">Apart from it: what the phones' secrets are encrypted with, and the cookies.</param>
/// <param name="Domain">Under which the panel is on the internet. Null: it is not.</param>
/// <param name="WebPort">For the program in front of it that has the certificate. Docker opens it to nobody else.</param>
/// <param name="Pictures">Of the game's heroes and items, with their names. The folder can be empty.</param>
/// <param name="Port">Docker opens it on this computer alone, never to the network.</param>
internal sealed record PanelSettings(string Data, string Keys, string SwitchPlace, string DeskPlace, IPAddress Address, int Port, string? Domain = null, int WebPort = 0, string Pictures = "/pictures");

internal static class PanelApp
{
    /// <summary>The name of the rule for what only an admin may do.</summary>
    public const string AdminOnly = "admin";

    /// <summary>Signed in with the password and the phone, not only with the first.</summary>
    private const string Method = "amr", BothSteps = "mfa";

    public static async Task<WebApplication> BuildAsync(PanelSettings settings, TimeProvider? clock = null)
    {
        Directory.CreateDirectory(settings.Data);
        MoveKeys(Path.Combine(settings.Data, "keys"), settings.Keys);
        var builder = WebApplication.CreateBuilder(new WebApplicationOptions { ContentRootPath = AppContext.BaseDirectory, ApplicationName = typeof(PanelApp).Assembly.GetName().Name });
        builder.Configuration.Sources.Clear();  // Nothing from the environment decides who gets in
        builder.Logging.ClearProviders().AddSimpleConsole(line => (line.SingleLine, line.TimestampFormat) = (true, "HH:mm:ss "))
            .AddFilter("Microsoft", LogLevel.Warning).AddFilter("Microsoft.AspNetCore.DataProtection", LogLevel.Error);
        builder.WebHost.ConfigureKestrel(server =>
        {
            server.AddServerHeader = false;
            server.Limits.MaxRequestBodySize = 64 * 1024;
            server.Listen(settings.Address, settings.Port);
            if (settings.Domain is not null)
            {
                server.Listen(settings.Address, settings.WebPort, port => port.MarkAsWeb());
            }
        });

        var services = builder.Services;
        services.AddSingleton(clock ?? TimeProvider.System).AddSingleton(new SwitchLine(settings.SwitchPlace)).AddSingleton(new DoorLine(settings.DeskPlace)).AddSingleton<Watch>().AddHostedService(all => all.GetRequiredService<Watch>())
            .AddSingleton<RestartClock>().AddHostedService(all => all.GetRequiredService<RestartClock>());
        services.AddSingleton(settings).AddSingleton<GuessLimit>().AddSingleton<KnownBrowser>().AddSingleton<SetupCode>().AddSingleton<PhoneCode>().AddScoped<DiaryKeeper>().AddScoped<ServerActs>().AddScoped<Invitations>().AddScoped<NewAccounts>();
        services.AddDbContext<PanelDb>(db => db.UseSqlite($"Data Source={Path.Combine(settings.Data, "panel.db")}"));
        services.AddDataProtection().SetApplicationName("Phylum.Panel").PersistKeysToFileSystem(new DirectoryInfo(settings.Keys));

        services.AddIdentityCore<PanelUser>(identity =>
        {
            identity.Password.RequiredLength = 12;  // Length is what counts. Rules about signs only lead to "Password1!"
            (identity.Password.RequireDigit, identity.Password.RequireLowercase, identity.Password.RequireUppercase, identity.Password.RequireNonAlphanumeric) = (false, false, false, false);
            identity.Password.RequiredUniqueChars = 5;
            identity.User.AllowedUserNameCharacters = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 -_.";
            identity.Lockout.MaxFailedAccessAttempts = 5;
            identity.Lockout.DefaultLockoutTimeSpan = TimeSpan.FromMinutes(5);
        }).AddUserStore<PanelUserStore>().AddClaimsPrincipalFactory<PanelUserClaims>().AddSignInManager().AddDefaultTokenProviders();
        services.Configure<PasswordHasherOptions>(hashing => hashing.IterationCount = 600_000);  // What OWASP asks for with SHA-512 and more

        services.AddAuthentication(IdentityConstants.ApplicationScheme).AddIdentityCookies(cookies =>
        {
            cookies.ApplicationCookie!.Configure(cookie =>
            {
                Harden(cookie.Cookie, "phylum-panel");
                (cookie.Events.OnSigningIn, cookie.Events.OnValidatePrincipal) = (SessionGuard.BeginAsync, SessionGuard.CheckAsync);
                // The page asks for data, and a way to another page would be no answer to that
                cookie.Events.OnRedirectToLogin = context => Refuse(context, StatusCodes.Status401Unauthorized);
                cookie.Events.OnRedirectToAccessDenied = context => Refuse(context, StatusCodes.Status403Forbidden);
                (cookie.ExpireTimeSpan, cookie.SlidingExpiration) = (TimeSpan.FromHours(12), true);
            });
            cookies.TwoFactorUserIdCookie!.Configure(cookie => Harden(cookie.Cookie, "phylum-panel-half"));
        });
        services.AddAuthorizationBuilder().SetFallbackPolicy(SignedIn().Build()).AddPolicy(AdminOnly, SignedIn().RequireRole(nameof(PanelRole.Admin)).Build());

        var app = builder.Build();
        app.Use(async (context, next) =>
        {
            var head = context.Response.Headers;
            head.ContentSecurityPolicy = "default-src 'none'; script-src 'self'; style-src 'self'; font-src 'self'; img-src 'self' data:; connect-src 'self'; form-action 'self'; base-uri 'none'; frame-ancestors 'none'";
            head.XContentTypeOptions = "nosniff";
            head["Referrer-Policy"] = "no-referrer";
            head["Cross-Origin-Resource-Policy"] = "same-origin";
            head.CacheControl = "no-store";
            if (!WebEntrance.Admit(context, settings.Domain) || IsForeign(context.Request))
            {
                context.Response.StatusCode = StatusCodes.Status400BadRequest;
                return;
            }
            await next(context);
        });
        app.UseExceptionHandler(fault => fault.Run(context => context.Response.WriteAsJsonAsync(new Trouble("Something went wrong. The panel's log says what: docker compose logs panel"))));
        // The page itself has nothing secret in it. All that it shows, it asks for below
        app.UseStaticFiles(new StaticFileOptions
        {
            OnPrepareResponse = file =>
            {
                if (file.Context.Request.Path.StartsWithSegments("/assets", StringComparison.Ordinal))
                {
                    file.Context.Response.Headers.CacheControl = "public, max-age=31536000, immutable";  // A new one has a new name
                }
            },
        });
        app.UseRouting();
        app.UseAuthentication();
        app.UseAuthorization();
        app.MapAccounts();
        app.MapServer();
        app.MapPlayers();
        app.MapCatalogue();
        app.MapSettings();
        app.MapRestarts();
        app.MapFleets();
        app.MapBackups();
        app.MapUsers();
        app.MapFallback("/api/{**rest}", () => Results.NotFound());
        app.MapFallbackToFile("index.html").AllowAnonymous();

        await using var scope = app.Services.CreateAsyncScope();
        await scope.ServiceProvider.GetRequiredService<PanelDb>().Database.MigrateAsync();
        await ((PanelUserStore)scope.ServiceProvider.GetRequiredService<IUserStore<PanelUser>>()).CloseOldOnesAsync(CancellationToken.None);
        return app;
    }

    /// <summary>They lay beside the database once, where whoever took one had both.</summary>
    private static void MoveKeys(string from, string to)
    {
        Directory.CreateDirectory(to);
        if (!Directory.Exists(from) || Path.GetFullPath(from) == Path.GetFullPath(to))
        {
            return;
        }
        foreach (var key in Directory.GetFiles(from))
        {
            File.Copy(key, Path.Combine(to, Path.GetFileName(key)), overwrite: true);  // The two folders can be on different disks
        }
        Directory.Delete(from, recursive: true);
    }

    /// <summary>No "secure": the way from the browser to here does not leave the computer, and there is no certificate for that.</summary>
    private static void Harden(CookieBuilder cookie, string name) =>
        (cookie.Name, cookie.HttpOnly, cookie.SameSite, cookie.SecurePolicy) = (name, true, SameSiteMode.Strict, CookieSecurePolicy.SameAsRequest);

    private static AuthorizationPolicyBuilder SignedIn() => new AuthorizationPolicyBuilder().RequireAuthenticatedUser().RequireClaim(Method, BothSteps);

    private static Task Refuse(RedirectContext<CookieAuthenticationOptions> context, int status)
    {
        context.Response.StatusCode = status;
        return Task.CompletedTask;
    }

    /// <summary>As the door knows them, which writes down who did what.</summary>
    public static Giver GiverOf(ClaimsPrincipal who) => new(who.Identity!.Name!, who.IsInRole(nameof(PanelRole.Admin)));

    public static bool IsIn(ClaimsPrincipal who) => who.Identity?.IsAuthenticated == true && who.HasClaim(Method, BothSteps);

    /// <summary>
    /// An order that a page from elsewhere gives in the host's name. The cookie alone does not stop that: for a browser, all ports of this computer
    /// are one site. But with each order it says which page it comes from, and no page can change that.
    /// </summary>
    private static bool IsForeign(HttpRequest request) =>
        !HttpMethods.IsGet(request.Method) && !HttpMethods.IsHead(request.Method) && !string.Equals(request.Headers.Origin, $"{request.Scheme}://{request.Host}", StringComparison.OrdinalIgnoreCase);
}
