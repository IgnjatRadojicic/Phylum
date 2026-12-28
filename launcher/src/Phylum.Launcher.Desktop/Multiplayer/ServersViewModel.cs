using System.Collections.ObjectModel;
using CommunityToolkit.Mvvm.Input;
using Phylum.Launcher.Application.Servers;
using Phylum.Launcher.Domain.Servers;

namespace Phylum.Launcher.Desktop.Multiplayer;

/// <summary>The servers that the player has added.</summary>
internal sealed partial class ServersViewModel(SavedServerService service, JoinViewModel join)
{
    public ObservableCollection<SavedServerViewModel> Items { get; } = [];

    public async Task LoadAsync()
    {
        Items.Clear();
        foreach (var server in await service.GetAsync())
        {
            Items.Add(RowOf(server));
        }
    }

    [RelayCommand]
    private void StartAdd() => join.Step = new AddServerStep(service, Show, join.LeaveStepCommand);

    private void Show(SavedServer server)
    {
        Items.Add(RowOf(server));
        join.Step = null;
    }

    private SavedServerViewModel RowOf(SavedServer server) => new(server, join, RemoveAsync);

    private async Task RemoveAsync(SavedServerViewModel row)
    {
        await service.RemoveAsync(row.Server);
        Items.Remove(row);
    }
}

internal sealed partial class SavedServerViewModel(SavedServer server, JoinViewModel join, Func<SavedServerViewModel, Task> remove)
{
    public SavedServer Server => server;

    public string Name => server.Name.Value;

    /// <summary>Without the key, which says nothing to people.</summary>
    public string Address { get; } = ServerAddress.TryCreate(server.Address.Host, server.Address.Port, null, out var plain) ? plain.ToString() : "";

    public JoinTarget Target { get; } = JoinTarget.Of(server);

    public JoinViewModel Join => join;

    [RelayCommand]
    private void LostAccount() => join.AskForRecoveryCode(Target);

    [RelayCommand]
    private Task Remove() => remove(this);
}
