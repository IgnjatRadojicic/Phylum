using System.Net.Sockets;
using System.Text;
using Microsoft.Extensions.Hosting;
using Microsoft.Extensions.Logging;
using Phylum.Launcher.Application.Friends;
using Phylum.Launcher.Infrastructure;

namespace Phylum.Server;

/// <summary>
/// Takes orders from <c>phylum-server invite</c> and the like, through a socket in the data folder. It is a file and not a
/// port: nobody can reach it over the network, and only the server's own user may open it.
/// </summary>
internal sealed partial class Desk(LauncherFolders folders, OpenedDoor opened, ILogger<Desk> logger) : BackgroundService
{
    private const int LongestOrder = 200;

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
                await caller.SendAsync(Encoding.UTF8.GetBytes(Answer(await ReadAsync(caller, time.Token)) + "\n"), time.Token);
            }
            catch (Exception fault) when (fault is SocketException or OperationCanceledException)
            {
                LogBroken(fault.Message);
            }
        }
    }

    private string Answer(string order)
    {
        if (opened.Now is not { } door)
        {
            return "The server is not open yet. Try again in a moment.";
        }
        switch (order.Split(' ', 2))
        {
            case ["invite"]:
                return door.Invite().ToCode();
            case ["who"]:
                return Tell(door);
            case ["remove", var name]:
                return Remove(door, name);
            default:
                return "There is no such order.";
        }
    }

    private static string Tell(IOpenDoor door)
    {
        var all = door.Visitors.Select(visitor => visitor.Name.Value).Order(StringComparer.OrdinalIgnoreCase)
            .Concat(door.Away.Select(visitor => $"{visitor.Name.Value} (gone, may come back)").Order(StringComparer.OrdinalIgnoreCase)).ToList();
        return all.Count == 0 ? "Nobody is here." : string.Join('\n', all);
    }

    private string Remove(IOpenDoor door, string name)
    {
        var isHere = Find(door.Visitors, name);
        if ((isHere ?? Find(door.Away, name)) is not { } gone)
        {
            return $"{name} is not here, and could not come back either.";
        }
        LogRemoved(gone.Name.Value);
        _ = SendAwayAsync(door, gone);  // They get their progress first, which can take half a minute. Nobody has to wait for that
        return isHere is null ? $"{gone.Name.Value} can come back only with a new code." : $"{gone.Name.Value} is being sent home, and can come back only with a new code.";
    }

    private static Visitor? Find(IReadOnlyList<Visitor> among, string name) =>
        among.FirstOrDefault(visitor => string.Equals(visitor.Name.Value, name, StringComparison.OrdinalIgnoreCase));

    private async Task SendAwayAsync(IOpenDoor door, Visitor gone)
    {
        try
        {
            await door.RemoveAsync(gone.Key);
        }
#pragma warning disable CA1031  // Nobody waits for this one, so it has to tell itself
        catch (Exception fault)
        {
            LogNotRemoved(fault, gone.Name.Value);
        }
#pragma warning restore CA1031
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
    public static async Task<string?> AskAsync(LauncherFolders folders, string order, CancellationToken cancellation)
    {
        using var socket = new Socket(AddressFamily.Unix, SocketType.Stream, ProtocolType.Unspecified);
        try
        {
            await socket.ConnectAsync(new UnixDomainSocketEndPoint(PlaceIn(folders)), cancellation);
        }
        catch (SocketException)
        {
            return null;
        }
        await socket.SendAsync(Encoding.UTF8.GetBytes(order + "\n"), cancellation);
        using var reader = new StreamReader(new NetworkStream(socket));
        return (await reader.ReadToEndAsync(cancellation)).TrimEnd('\n');
    }

    [LoggerMessage(LogLevel.Information, "An order was not finished: {Reason}")]
    private partial void LogBroken(string reason);

    [LoggerMessage(LogLevel.Error, "{Name} could not be sent home properly")]
    private partial void LogNotRemoved(Exception fault, string name);

    [LoggerMessage(LogLevel.Information, "{Name} was sent away by the admin")]
    private partial void LogRemoved(string name);
}
