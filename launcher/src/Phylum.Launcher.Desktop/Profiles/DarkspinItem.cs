using System.Windows.Input;
using Avalonia.Media.Imaging;

namespace Phylum.Launcher.Desktop.Profiles;

/// <summary>One profile of Darkspin that the player can bring along.</summary>
internal sealed record DarkspinItem(string Name, string Contents, Bitmap? Image, ICommand Take);
