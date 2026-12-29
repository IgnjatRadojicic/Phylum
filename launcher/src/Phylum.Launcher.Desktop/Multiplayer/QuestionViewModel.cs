using Avalonia.Media.Imaging;
using CommunityToolkit.Mvvm.Input;
using Phylum.Launcher.Application.Friends;

namespace Phylum.Launcher.Desktop.Multiplayer;

/// <summary>Somebody with the code, or a friend, stands at the door. The name is what they say, so the player decides.</summary>
internal sealed partial class QuestionViewModel(Visitor visitor, Bitmap? image)
{
    private readonly TaskCompletionSource<HostAnswer> _answer = new();

    public string Name => visitor.Name.Value;

    public Bitmap? Image => image;

    public string Text => visitor.Past switch
    {
        VisitorPast.Friend => $"{Name} wants to join your server.",
        VisitorPast.None => $"{Name} wants to join your server for the first time.",
        VisitorPast.WasHere => $"{Name} wants to join your server. You have let this player in before.",
        VisitorPast.OnlyTheName => $"Careful: {Name} was here before, but this player has another key. Ask your friend whether it is really them.",
        _ => throw new InvalidOperationException($"No text for {visitor.Past}."),
    };

    /// <summary>Else the player can add them now.</summary>
    public bool IsFriend => visitor.Past == VisitorPast.Friend;

    public bool IsDoubtful => visitor.Past == VisitorPast.OnlyTheName;

    /// <summary>No as well if the friend gives up before.</summary>
    public async Task<HostAnswer> AnswerAsync(CancellationToken cancellation)
    {
        await using var givingUp = cancellation.Register(() => _answer.TrySetResult(HostAnswer.Refuse));
        return await _answer.Task;
    }

    [RelayCommand]
    private void LetIn() => _answer.TrySetResult(HostAnswer.LetIn);

    [RelayCommand]
    private void AddFriend() => _answer.TrySetResult(HostAnswer.AddFriend);

    [RelayCommand]
    private void Refuse() => _answer.TrySetResult(HostAnswer.Refuse);
}
