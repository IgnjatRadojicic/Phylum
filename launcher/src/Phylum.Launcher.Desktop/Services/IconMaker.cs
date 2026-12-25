using Avalonia;
using Avalonia.Media;
using Avalonia.Media.Imaging;
using Phylum.Launcher.Domain.Servers;

namespace Phylum.Launcher.Desktop.Services;

internal sealed class IconMaker : IIconMaker
{
    public ServerIcon? Make(Stream picture)
    {
        try
        {
            using var whole = new Bitmap(picture);
            using var small = new RenderTargetBitmap(new PixelSize(ServerIcon.Side, ServerIcon.Side));
            using (var drawing = small.CreateDrawingContext())
            using (drawing.PushRenderOptions(new RenderOptions { BitmapInterpolationMode = BitmapInterpolationMode.HighQuality }))
            {
                var side = Math.Min(whole.Size.Width, whole.Size.Height);
                var middle = new Rect(whole.Size).CenterRect(new Rect(0, 0, side, side));
                drawing.DrawImage(whole, middle, new Rect(0, 0, ServerIcon.Side, ServerIcon.Side));
            }
            using var png = new MemoryStream();
            small.Save(png, PngBitmapEncoderOptions.Default);
            return ServerIcon.TryCreate(png.ToArray(), out var icon) ? icon : null;
        }
        catch (ArgumentException)
        {
            // How Avalonia says that it cannot read the picture
            return null;
        }
    }
}
