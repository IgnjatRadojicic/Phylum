namespace Phylum.Panel.Api;

/// <summary>The names and pictures of the game's heroes and items. They come from the host's own game, so only those who are signed in get them.</summary>
internal static class CatalogueApi
{
    public static void MapCatalogue(this WebApplication app)
    {
        var catalogue = app.MapGroup("/api/catalogue");
        // Asked for anew each time, so that the panel notices when a host brings the game's data later
        catalogue.MapGet("", (PanelSettings settings) => Send(settings, "catalogue.json", "application/json", isKept: false));
        // Only numbers: no path can be made of them
        catalogue.MapGet("/heroes/{noun}", (uint noun, PanelSettings settings) => Send(settings, Path.Combine("heroes", FormattableString.Invariant($"{noun}.png")), "image/png", isKept: true));
        catalogue.MapGet("/items/{picture}", (uint picture, PanelSettings settings) => Send(settings, Path.Combine("items", FormattableString.Invariant($"{picture}.png")), "image/png", isKept: true));
    }

    private static IResult Send(PanelSettings settings, string name, string kind, bool isKept)
    {
        var path = Path.Combine(settings.Pictures, name);
        return File.Exists(path) ? new Kept(Results.File(path, kind), isKept) : Results.NotFound(new Trouble("This server has no pictures and names of the game yet"));
    }

    private sealed class Kept(IResult file, bool isKept) : IResult
    {
        public Task ExecuteAsync(HttpContext httpContext)
        {
            if (isKept)
            {
                httpContext.Response.Headers.CacheControl = "private, max-age=86400";  // A page has a hundred of them
            }
            return file.ExecuteAsync(httpContext);
        }
    }
}
