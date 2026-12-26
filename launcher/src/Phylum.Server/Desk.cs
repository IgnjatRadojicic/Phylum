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
        try
        {
            while (true)
            {
                using var caller = await socket.AcceptAsync(stop);
                try
                {
                    using var time = CancellationTokenSource.CreateLinkedTokenSource(stop);
                    time.CancelAfter(Patience);
                    var order = await ReadAsync(caller, time.Token);
                    await caller.SendAsync(Encoding.UTF8.GetBytes(await AnswerAsync(order) + "\n"), time.Token);
                }
                catch (Exception fault) when (fault is SocketException || fault is OperationCanceledException && !stop.IsCancellationRequested)
                {
                    LogBroken(fault.Message);
                }
            }
        }
        catch (OperationCanceledException)
        {
            File.Delete(place);
        }
    }

    internal async Task<string> AnswerAsync(string order)
    {
        if (opened.Now is not { } door)
        {
            return "The server is not open yet. Try again in a moment.";
        }
        var parts = order.Split(' ', 2);
        switch (parts)
        {
            case ["invite"]:
                return door.Invite().ToCode();
            case ["who"]:
                var here = door.Visitors;
                return here.Count == 0 ? "Nobody is here." : string.Join('\n', here.Select(visitor => visitor.Name.Value).Order(StringComparer.OrdinalIgnoreCase));
            case ["remove", var name]:
                if (door.Visitors.FirstOrDefault(visitor => string.Equals(visitor.Name.Value, name, StringComparison.OrdinalIgnoreCase)) is not { } gone)
                {
                    return $"{name} is not here.";
                }
                await door.RemoveAsync(gone.Key);
                LogRemoved(gone.Name.Value);
                return $"{gone.Name.Value} is gone and needs a new code to come back.";
            default:
                return "There is no such order.";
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

    [LoggerMessage(LogLevel.Information, "{Name} was sent away by the admin")]
    private partial void LogRemoved(string name);
}
