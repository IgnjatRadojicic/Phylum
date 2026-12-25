namespace Phylum.Launcher.Application.Logs;

/// <summary>Everything that helps with a bug report, in one file. It holds no saves, keys, passwords or names.</summary>
public interface ILogPack
{
    Task WriteAsync(Stream target, CancellationToken cancellation);
}
