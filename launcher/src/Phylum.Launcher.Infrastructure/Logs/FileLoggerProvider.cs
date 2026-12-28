using System.Globalization;
using Microsoft.Extensions.Logging;

namespace Phylum.Launcher.Infrastructure.Logs;

/// <summary>
/// Writes the launcher's own log to <c>launcher.log</c>. When it has grown large it starts anew: on a server it may be months until the next
/// start, and anybody can make it longer by knocking at the door again and again.
/// </summary>
internal sealed class FileLoggerProvider : ILoggerProvider
{
    private readonly Lock _oneLine = new();
    private readonly LauncherFolders _folders;
    private StreamWriter? _file;

    public FileLoggerProvider(LauncherFolders folders)
    {
        _folders = folders;
        Begin();
    }

    internal long Most { get; init; } = 50 * 1024 * 1024;

    public ILogger CreateLogger(string categoryName) => new FileLogger(this, categoryName[(categoryName.LastIndexOf('.') + 1)..]);

    public void Dispose()
    {
        lock (_oneLine)
        {
            _file?.Dispose();
        }
    }

    private void Begin()
    {
        try
        {
            var path = LogFile.StartNew(_folders.Logs, "launcher");
            _file = new StreamWriter(new FileStream(path, FileMode.Create, FileAccess.Write, FileShare.ReadWrite)) { AutoFlush = true };
        }
        catch (Exception fault) when (fault is IOException or UnauthorizedAccessException)
        {
            _file = null;  // Another launcher has it, or the disk is full. No reason not to play
        }
    }

    private void Write(string line)
    {
        lock (_oneLine)
        {
            try
            {
                _file?.WriteLine(line);
                if (_file?.BaseStream.Position > Most)
                {
                    _file.Dispose();
                    Begin();
                }
            }
            catch (Exception fault) when (fault is IOException or ObjectDisposedException)
            {
                // A log that cannot be written must not stop what it is about
            }
        }
    }

    private sealed class FileLogger(FileLoggerProvider file, string source) : ILogger
    {
        public IDisposable? BeginScope<TState>(TState state) where TState : notnull => null;

        public bool IsEnabled(LogLevel logLevel) => logLevel is >= LogLevel.Information and not LogLevel.None;

        public void Log<TState>(LogLevel logLevel, EventId eventId, TState state, Exception? exception, Func<TState, Exception?, string> formatter)
        {
            if (IsEnabled(logLevel))
            {
                var time = DateTime.Now.ToString("yyyy-MM-dd HH:mm:ss.fff", CultureInfo.InvariantCulture);
                file.Write($"{time} {logLevel} {source}: {formatter(state, exception)}{(exception is null ? "" : Environment.NewLine)}{exception}");
            }
        }
    }
}
