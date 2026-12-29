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
/// <param name="forThePanel">Another place, for the panel's user, who is in the same group. The folder has to be there, and is closed to all others.</param>
internal sealed partial class Desk(LauncherFolders folders, Orders orders, ILogger<Desk> logger, string? forThePanel = null) : BackgroundService
{
    /// <summary>All settings have to fit into one of the panel's.</summary>
    private const int LongestOrder = 1000, LongestOfThePanel = 64 * 1024;

    /// <summary>The answers that mean that nothing was done.</summary>
    public const string Failed = "The server could not do that. Its log says why.", TooLong = "That is too long.";

    private static readonly TimeSpan Patience = TimeSpan.FromSeconds(5);

    public static string PlaceIn(LauncherFolders folders) => Path.Combine(folders.Data, "orders.sock");

    protected override async Task ExecuteAsync(CancellationToken stop)
    {
        var place = forThePanel ?? PlaceIn(folders);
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
                Socket caller;
                try
                {
                    caller = await socket.AcceptAsync(stop);
                }
                catch (SocketException)
                {
                    await Task.Delay(100, stop);  // Such as too many open files. It may pass, and must not end the server
                    continue;
                }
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
                var order = (await ReadAsync(caller, time.Token)).Split(DeskTalk.Between, StringSplitOptions.RemoveEmptyEntries);
                var answer = forThePanel is null ? await orders.DoAsync(order, Giver.Console, time.Token)
                    : order is [DeskTalk.As, DeskTalk.Admin or DeskTalk.Moderator, var name, .. var rest] ? await orders.DoAsync(rest, new Giver(name, order[1] == DeskTalk.Admin), time.Token)
                    : Orders.None;
                await caller.SendAsync(Encoding.UTF8.GetBytes(answer + "\n"), time.Token);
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

    private void Bind(Socket socket, string place)
    {
        if (forThePanel is not null)
        {
            socket.Bind(new UnixDomainSocketEndPoint(place));
            File.SetUnixFileMode(place, UnixFileMode.UserRead | UnixFileMode.UserWrite | UnixFileMode.GroupRead | UnixFileMode.GroupWrite);
            return;
        }
        // From the first moment for this user alone, not only once the rights are changed. The folder is closed to others as well
        File.SetUnixFileMode(Path.GetDirectoryName(place)!, UnixFileMode.UserRead | UnixFileMode.UserWrite | UnixFileMode.UserExecute);
        socket.Bind(new UnixDomainSocketEndPoint(place));
        File.SetUnixFileMode(place, UnixFileMode.UserRead | UnixFileMode.UserWrite);
    }

    private async Task<string> ReadAsync(Socket caller, CancellationToken cancellation)
    {
        var order = new byte[forThePanel is null ? LongestOrder : LongestOfThePanel];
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
    public static async Task<string?> AskAsync(LauncherFolders folders, IReadOnlyList<string> order, CancellationToken cancellation)
    {
        if (Encoding.UTF8.GetByteCount(string.Join(DeskTalk.Between, order)) >= LongestOrder)
        {
            return TooLong;
        }
        return await DeskTalk.AskAsync(PlaceIn(folders), order, cancellation) is { } answer ? answer.Length > 0 ? answer : Failed : null;
    }

    [LoggerMessage(LogLevel.Information, "An order was not finished: {Reason}")]
    private partial void LogBroken(string reason);

    [LoggerMessage(LogLevel.Error, "An order failed")]
    private partial void LogFailed(Exception fault);
}
