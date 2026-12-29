using System.Collections.ObjectModel;
using CommunityToolkit.Mvvm.Input;
using Phylum.Launcher.Application.Servers;
using Phylum.Launcher.Domain.Servers;

namespace Phylum.Launcher.Desktop.Multiplayer;

/// <summary>The servers that the player has added.</summary>
internal sealed partial class ServersViewModel
{
    private readonly SavedServerService _service;
    private readonly JoinViewModel _join;

    public ServersViewModel(SavedServerService service, JoinViewModel join)
    {
        (_service, _join) = (service, join);
        join.PropertyChanged += (_, change) =>
        {
            if (change.PropertyName == nameof(JoinViewModel.IsIn) && join.IsIn && join.Target.Address is { } address)
            {
                RememberCommand.Execute(address);
            }
        };
    }

    public ObservableCollection<SavedServerViewModel> Items { get; } = [];

    public async Task LoadAsync()
    {
        Items.Clear();
        foreach (var server in await _service.GetAsync())
        {
            Items.Add(RowOf(server));
        }
    }

    /// <summary>We are in there. It may have been with a code, which works no second time.</summary>
    [RelayCommand]
    private async Task Remember(ServerAddress address)
    {
        if ((await _service.AddAsync(address.ToString(), name: null)).Value is { } added)
        {
            Items.Add(RowOf(added));
        }
    }

    [RelayCommand]
    private void StartAdd() => _join.Step = new AddServerStep(_service, Show, _join.LeaveStepCommand);

    private void Show(SavedServer server)
    {
        Items.Add(RowOf(server));
        _join.Step = null;
    }

    private SavedServerViewModel RowOf(SavedServer server) => new(server, _join, RemoveAsync);

    private async Task RemoveAsync(SavedServerViewModel row)
    {
        await _service.RemoveAsync(row.Server);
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
