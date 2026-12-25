using Avalonia.Media.Imaging;
using CommunityToolkit.Mvvm.Input;
using Phylum.Launcher.Application.Friends;

namespace Phylum.Launcher.Desktop.Multiplayer;

/// <summary>Somebody with a valid code stands at the door. The name is what they say, so the player decides.</summary>
internal sealed partial class QuestionViewModel(Visitor visitor, Bitmap? image)
{
    private readonly TaskCompletionSource<bool> _answer = new();

    public string Name => visitor.Name.Value;

    public Bitmap? Image => image;

    public string Text => $"{Name} wants to join your server.";

    /// <summary>No as well if the friend gives up before.</summary>
    public async Task<bool> AnswerAsync(CancellationToken cancellation)
    {
        await using var givingUp = cancellation.Register(() => _answer.TrySetResult(false));
        return await _answer.Task;
    }

    [RelayCommand]
    private void LetIn() => _answer.TrySetResult(true);

    [RelayCommand]
    private void Refuse() => _answer.TrySetResult(false);
}
