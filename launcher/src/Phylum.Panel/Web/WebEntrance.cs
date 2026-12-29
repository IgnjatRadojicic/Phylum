using System.Net;
using Microsoft.AspNetCore.Connections;
using Microsoft.AspNetCore.Connections.Features;
using Microsoft.AspNetCore.Server.Kestrel.Core;

namespace Phylum.Panel.Web;

/// <summary>
/// The way in over the internet, if the host has a domain for it. In front of it is a program that has the certificate (Caddy), and only that one
/// reaches this port. So what it says about the caller counts here, and nowhere else.
/// </summary>
internal static class WebEntrance
{
    private const string Mark = "phylum.web", From = "X-Forwarded-For";

    /// <summary>Marks each connection of this port, before anything that the caller sends is read.</summary>
    public static void MarkAsWeb(this ListenOptions port) => port.Use(next => connection =>
    {
        connection.Items[Mark] = true;
        return next(connection);
    });

    /// <summary>Whether somebody comes over the internet, and not from the server's own computer or through SSH.</summary>
    public static bool IsFromWeb(this HttpContext context) => context.Features.Get<IConnectionItemsFeature>()?.Items.ContainsKey(Mark) == true;

    /// <param name="domain">Null: there is no such way in.</param>
    /// <returns>False if this is no place where the panel is.</returns>
    public static bool Admit(HttpContext context, string? domain)
    {
        if (!context.IsFromWeb())
        {
            // A page elsewhere could have its own name lead to 127.0.0.1, and would then be one of ours for the browser
            return context.Request.Host.Host is "localhost" or "127.0.0.1" or "[::1]";
        }
        // The last one is what our own program has put there. Those before it can be anything
        if (domain is null || !string.Equals(context.Request.Host.Value, domain, StringComparison.OrdinalIgnoreCase) || !IPAddress.TryParse(context.Request.Headers[From].ToString().Split(',')[^1].Trim(), out var caller))
        {
            return false;
        }
        context.Request.Scheme = Uri.UriSchemeHttps;
        context.Connection.RemoteIpAddress = caller;
        context.Response.Headers.StrictTransportSecurity = "max-age=31536000";
        return true;
    }
}
