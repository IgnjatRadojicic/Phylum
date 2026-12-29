using System.Globalization;
using System.Net;
using System.Net.Sockets;
using Phylum.Switch;

namespace Phylum.Panel.Server;

/// <summary>The panel's end of the line to the switch.</summary>
internal sealed class SwitchLine : IDisposable
{
    private readonly HttpClient _http;

    public SwitchLine(string place) => _http = new HttpClient(new SocketsHttpHandler
    {
        ConnectCallback = async (_, cancellation) =>
        {
            var line = new Socket(AddressFamily.Unix, SocketType.Stream, ProtocolType.Unspecified);
            try
            {
                await line.ConnectAsync(new UnixDomainSocketEndPoint(place), cancellation);
                return new NetworkStream(line, ownsSocket: true);
            }
            catch
            {
                line.Dispose();
                throw;
            }
        },
    })
    {
        BaseAddress = new Uri("http://switch"),
        Timeout = TimeSpan.FromSeconds(15),
    };

    public void Dispose() => _http.Dispose();

    /// <returns>Null if the switch does not answer.</returns>
    public async Task<SwitchStatus?> StatusAsync(CancellationToken cancellation)
    {
        try
        {
            return await _http.GetFromJsonAsync(new Uri("/status", UriKind.Relative), SwitchJson.Default.SwitchStatus, cancellation);
        }
        catch (Exception fault) when (fault is HttpRequestException or OperationCanceledException && !cancellation.IsCancellationRequested)
        {
            return null;
        }
    }

    /// <returns>Null if there is no such part of the server, or the switch does not answer.</returns>
    public async Task<LogPart?> LogAsync(string service, string? after, CancellationToken cancellation)
    {
        try
        {
            return await _http.GetFromJsonAsync(new Uri($"/log/{Uri.EscapeDataString(service)}?after={Uri.EscapeDataString(after ?? "")}", UriKind.Relative), SwitchJson.Default.LogPart, cancellation);
        }
        catch (Exception fault) when (fault is HttpRequestException or OperationCanceledException && !cancellation.IsCancellationRequested)
        {
            return null;
        }
    }

    /// <param name="fleets">How many of them are to run. Null: all.</param>
    /// <returns>False if it is still busy, or does not answer.</returns>
    public async Task<bool> DoAsync(SwitchAct act, int? fleets)
    {
        try
        {
            using var answer = await _http.PostAsync(new Uri(fleets is { } count ? string.Create(CultureInfo.InvariantCulture, $"/{act}?fleets={count}") : $"/{act}", UriKind.Relative), content: null);
            return answer.StatusCode == HttpStatusCode.Accepted;
        }
        catch (Exception fault) when (fault is HttpRequestException or OperationCanceledException)
        {
            return false;
        }
    }
}
