using Avalonia.Media.Imaging;
using CommunityToolkit.Mvvm.ComponentModel;
using CommunityToolkit.Mvvm.Input;
using Phylum.Launcher.Application.Servers;
using Phylum.Launcher.Desktop.Services;
using Phylum.Launcher.Domain.Servers;

namespace Phylum.Launcher.Desktop.Multiplayer;

/// <summary>The player's own server: its card while it is closed, the door to it once it is open.</summary>
internal sealed partial class HostViewModel(IServerCardStore cards, IIconMaker icons, IFilePicker files, DoorViewModel door) : ObservableObject
{
    private const string Unnamed = "Your server";

    private bool _isLoaded;
    private ServerIcon? _icon;

    public DoorViewModel Door { get; } = door;

    [ObservableProperty]
    public partial string Name { get; set; } = "";

    [ObservableProperty]
    public partial string Description { get; set; } = "";

    [ObservableProperty]
    public partial string? Message { get; private set; }

    [ObservableProperty]
    public partial bool IsProblem { get; private set; }

    /// <summary>What others will see, with the player alone on the server.</summary>
    public ServerRowViewModel Preview { get; } = new()
    {
        Name = Unnamed,
        Players = "1 / 4 players",
        Entry = "By code",
        Version = $"{typeof(HostViewModel).Assembly.GetName().Version?.ToString(3)}",
    };

    /// <summary>Only once, so that going back and forth keeps what is typed but not saved.</summary>
    public async Task LoadAsync()
    {
        if (_isLoaded)
        {
            return;
        }
        _isLoaded = true;
        if (await cards.LoadAsync(CancellationToken.None) is { } card)
        {
            Name = card.Name.Value;
            Description = card.Description.Value;
            Show(card.Icon);
        }
    }

    [RelayCommand]
    private async Task ChoosePicture()
    {
        await using var picture = await files.OpenPictureAsync();
        if (picture is null)
        {
            return;
        }
        if (icons.Make(picture) is { } icon)
        {
            Show(icon);
            Tell(null);
        }
        else
        {
            Tell("This picture cannot be read. Choose a PNG or JPEG.", isProblem: true);
        }
    }

    [RelayCommand(CanExecute = nameof(HasPicture))]
    private void RemovePicture() => Show(null);

    [RelayCommand]
    private async Task Save()
    {
        if (!ServerName.TryCreate(Name, out var name))
        {
            Tell($"The name needs 1 to {ServerName.MaxLength} characters, without emojis.", isProblem: true);
        }
        else if (!ServerDescription.TryCreate(Description, out var description))
        {
            Tell($"The description may have {ServerDescription.MaxLines} lines and {ServerDescription.MaxLength} characters, without emojis.", isProblem: true);
        }
        else
        {
            await cards.SaveAsync(new ServerCard(name, description, _icon), CancellationToken.None);
            Tell("Saved. The list of servers, where others will see it, comes later.");
        }
    }

    private bool HasPicture => _icon is not null;

    private void Show(ServerIcon? icon)
    {
        _icon = icon;
        Preview.Icon = icon is null ? null : new Bitmap(new MemoryStream(icon.Content.ToArray()));
        RemovePictureCommand.NotifyCanExecuteChanged();
    }

    private void Tell(string? message, bool isProblem = false) => (Message, IsProblem) = (message, isProblem);

    partial void OnNameChanged(string value) => Preview.Name = string.IsNullOrWhiteSpace(value) ? Unnamed : value.Trim();

    partial void OnDescriptionChanged(string value) => Preview.Description = value.Trim();
}
