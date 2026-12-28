using System.Net.Sockets;
using System.Text;
using Microsoft.Extensions.Hosting;
using Microsoft.Extensions.Logging;
using Phylum.Launcher.Infrastructure;

namespace Phylum.Server;

/// <summary>
/// Takes orders from <c>phylum-server invite</c> and the like, through a socket in the data folder. It is a file and not a
/// port: nobody can reach it over the network, and only the server's own user may open it.
/// </summary>
internal sealed partial class Desk(LauncherFolders folders, Orders orders, ILogger<Desk> logger) : BackgroundService
{
    private const int LongestOrder = 1000;

    /// <summary>The answers that mean that nothing was done.</summary>
    public const string Failed = "The server could not do that. Its log says why.", TooLong = "That is too long.";

    /// <summary>Between the words of an order: a name may have spaces.</summary>
    private const char Between = '\t';

    private static readonly TimeSpan Patience = TimeSpan.FromSeconds(5);

    public static string PlaceIn(LauncherFolders folders) => Path.Combine(folders.Data, "orders.sock");

    protected override async Task ExecuteAsync(CancellationToken stop)
    {
        var place = PlaceIn(folders);
        Directory.CreateDirectory(folders.Data);
        File.Delete(place);  // Left by one that was killed
        using var socket = new Socket(AddressFamily.Unix, SocketType.Stream, ProtocolType.Unspecified);
        Bind(socket, place);
        socket.Listen();
        var callers = new List<Task>();
        try
        {
            while (true)
            {
                var caller = await socket.AcceptAsync(stop);
                callers.RemoveAll(call => call.IsCompleted);
                callers.Add(ServeAsync(caller, stop));  // One who takes long must not keep the next from giving orders
            }
        }
        catch (OperationCanceledException)
        {
            File.Delete(place);
            await Task.WhenAll(callers);
        }
    }

    private async Task ServeAsync(Socket caller, CancellationToken stop)
    {
        using (caller)
        {
            using var time = CancellationTokenSource.CreateLinkedTokenSource(stop);
            time.CancelAfter(Patience);
            try
            {
                await caller.SendAsync(Encoding.UTF8.GetBytes(await orders.DoAsync((await ReadAsync(caller, time.Token)).Split(Between, StringSplitOptions.RemoveEmptyEntries), time.Token) + "\n"), time.Token);
            }
            catch (Exception fault) when (fault is SocketException or OperationCanceledException)
            {
                LogBroken(fault.Message);
                await TryTellAsync(caller);
            }
#pragma warning disable CA1031  // Such as a database that is away. The next order may work
            catch (Exception fault)
            {
                LogFailed(fault);
                await TryTellAsync(caller);
            }
#pragma warning restore CA1031
        }
    }

    /// <summary>Without a word, an admin could believe that a ban had worked.</summary>
    private static async Task TryTellAsync(Socket caller)
    {
        try
        {
            await caller.SendAsync(Encoding.UTF8.GetBytes(Failed + "\n"));
        }
        catch (SocketException)
        {
            // Gone. The other end takes silence for a failure too
        }
    }

    private static void Bind(Socket socket, string place)
    {
        // From the first moment for this user alone, not only once the rights are changed. The folder is closed to others as well
        File.SetUnixFileMode(Path.GetDirectoryName(place)!, UnixFileMode.UserRead | UnixFileMode.UserWrite | UnixFileMode.UserExecute);
        socket.Bind(new UnixDomainSocketEndPoint(place));
        File.SetUnixFileMode(place, UnixFileMode.UserRead | UnixFileMode.UserWrite);
    }

    private static async Task<string> ReadAsync(Socket caller, CancellationToken cancellation)
    {
        var order = new byte[LongestOrder];
        var length = 0;
        while (length < order.Length && await caller.ReceiveAsync(order.AsMemory(length), cancellation) is > 0 and var more)
        {
            length += more;
            if (order.AsSpan(0, length).IndexOf((byte)'\n') is >= 0 and var end)
            {
                return Encoding.UTF8.GetString(order, 0, end).Trim();
            }
        }
        return "";
    }

    /// <summary>The other end: gives an order to the server that runs with the same data folder.</summary>
    /// <returns>Its answer, or null if none is running, or it belongs to another user.</returns>
    public static async Task<string?> AskAsync(LauncherFolders folders, IEnumerable<string> order, CancellationToken cancellation)
    {
        var words = Encoding.UTF8.GetBytes(string.Join(Between, order.Select(word => word.Replace(Between, ' ').ReplaceLineEndings(" "))) + "\n");
        if (words.Length > LongestOrder)
        {
            return TooLong;
        }
        using var socket = new Socket(AddressFamily.Unix, SocketType.Stream, ProtocolType.Unspecified);
        try
        {
            await socket.ConnectAsync(new UnixDomainSocketEndPoint(PlaceIn(folders)), cancellation);
        }
        catch (SocketException)
        {
            return null;
        }
        await socket.SendAsync(words, cancellation);
        using var reader = new StreamReader(new NetworkStream(socket));
        return (await reader.ReadToEndAsync(cancellation)).TrimEnd('\n') is { Length: > 0 } answer ? answer : Failed;
    }

    [LoggerMessage(LogLevel.Information, "An order was not finished: {Reason}")]
    private partial void LogBroken(string reason);

    [LoggerMessage(LogLevel.Error, "An order failed")]
    private partial void LogFailed(Exception fault);
}
