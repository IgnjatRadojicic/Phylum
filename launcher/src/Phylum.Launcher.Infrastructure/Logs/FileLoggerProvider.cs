using System.Globalization;
using Microsoft.Extensions.Logging;

namespace Phylum.Launcher.Infrastructure.Logs;

/// <summary>Writes the launcher's own log to <c>launcher.log</c>.</summary>
internal sealed class FileLoggerProvider : ILoggerProvider
{
    private readonly Lock _oneLine = new();
    private readonly StreamWriter? _file;

    public FileLoggerProvider(LauncherFolders folders)
    {
        try
        {
            var path = LogFile.StartNew(folders.Logs, "launcher");
            _file = new StreamWriter(new FileStream(path, FileMode.Create, FileAccess.Write, FileShare.ReadWrite)) { AutoFlush = true };
        }
        catch (Exception fault) when (fault is IOException or UnauthorizedAccessException)
        {
            // Another launcher has it, or the disk is full. No reason not to play
        }
    }

    public ILogger CreateLogger(string categoryName) => new FileLogger(this, categoryName[(categoryName.LastIndexOf('.') + 1)..]);

    public void Dispose()
    {
        lock (_oneLine)
        {
            _file?.Dispose();
        }
    }

    private void Write(string line)
    {
        lock (_oneLine)
        {
            try
            {
                _file?.WriteLine(line);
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
