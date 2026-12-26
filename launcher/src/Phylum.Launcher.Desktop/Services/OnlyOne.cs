using System.IO.Pipes;
using System.Security.Cryptography;
using System.Text;

namespace Phylum.Launcher.Desktop.Services;

/// <summary>
/// One Phylum at a time for each data folder. A second one would unpack into the same folder, and could install an update
/// under a first that still has a game or friends. It asks the first to show its window instead, and ends.
/// </summary>
internal sealed class OnlyOne : IDisposable
{
    private readonly FileStream _lock;
    private readonly CancellationTokenSource _end = new();

    private OnlyOne(FileStream taken, string name)
    {
        _lock = taken;
        _ = ListenAsync(name, _end.Token);
    }

    /// <summary>The player has opened Phylum once more. Called from any thread.</summary>
    public event Action? Asked;

    /// <returns>To be held until the end. Null if another one runs.</returns>
    public static OnlyOne? TryTake(string folder)
    {
        Directory.CreateDirectory(folder);
        try
        {
            var file = new FileStream(Path.Combine(folder, "phylum.lock"), FileMode.OpenOrCreate, FileAccess.ReadWrite, FileShare.None);
            return new OnlyOne(file, NameOf(folder));
        }
        catch (IOException)
        {
            return null;
        }
    }

    /// <summary>The call itself is the message.</summary>
    public static void AskFirst(string folder)
    {
        try
        {
            using var call = new NamedPipeClientStream(".", NameOf(folder), PipeDirection.Out, PipeOptions.CurrentUserOnly);
            call.Connect(TimeSpan.FromSeconds(3));
        }
        catch (Exception fault) when (fault is TimeoutException or IOException or UnauthorizedAccessException)
        {
            // It is just ending, or does not listen. Then nothing happens, as before
        }
    }

    public void Dispose()
    {
        _end.Cancel();
        _end.Dispose();
        _lock.Dispose();
    }

    private async Task ListenAsync(string name, CancellationToken cancellation)
    {
        try
        {
            while (true)
            {
                await using var call = new NamedPipeServerStream(name, PipeDirection.In, 1, PipeTransmissionMode.Byte, PipeOptions.Asynchronous | PipeOptions.CurrentUserOnly);
                await call.WaitForConnectionAsync(cancellation);
                Asked?.Invoke();
            }
        }
        catch (Exception fault) when (fault is OperationCanceledException or IOException or UnauthorizedAccessException)
        {
            // Over, or this computer allows no such calls. A second Phylum still ends by itself
        }
    }

    // Short, because on Linux it is part of a path that may have 108 letters
    private static string NameOf(string folder) => $"phylum-{Convert.ToHexStringLower(SHA256.HashData(Encoding.UTF8.GetBytes(Path.GetFullPath(folder))))[..16]}";
}
