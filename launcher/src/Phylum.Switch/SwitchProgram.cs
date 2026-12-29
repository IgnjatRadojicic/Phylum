namespace Phylum.Switch;

internal static class SwitchProgram
{
    public static WebApplication Build(string place, Docker docker, string project)
    {
        Directory.CreateDirectory(Path.GetDirectoryName(place)!);
        File.Delete(place);  // Left by one that was killed
        var builder = WebApplication.CreateSlimBuilder();
        builder.Logging.ClearProviders().AddSimpleConsole(line => (line.SingleLine, line.TimestampFormat) = (true, "HH:mm:ss ")).AddFilter("Microsoft", LogLevel.Warning);
        builder.WebHost.ConfigureKestrel(server => server.ListenUnixSocket(place));
        builder.Services.ConfigureHttpJsonOptions(json => json.SerializerOptions.TypeInfoResolverChain.Insert(0, SwitchJson.Default));
        builder.Services.AddSingleton(services => ActivatorUtilities.CreateInstance<ServerSwitch>(services, docker, project));
        builder.Services.AddHostedService(services => services.GetRequiredService<ServerSwitch>());
        var app = builder.Build();
        app.Lifetime.ApplicationStarted.Register(() =>
        {
            if (!OperatingSystem.IsWindows())
            {
                // The panel is another user of the same group
                File.SetUnixFileMode(place, UnixFileMode.UserRead | UnixFileMode.UserWrite | UnixFileMode.GroupRead | UnixFileMode.GroupWrite);
            }
        });
        app.MapGet("/status", (ServerSwitch server) => server.Now);
        app.MapGet("/log/{service}", async (string service, string? after, ServerSwitch server, CancellationToken cancellation) =>
            await server.LogAsync(service, after, cancellation) is { } part ? Results.Ok(part) : Results.NotFound());
        foreach (var act in Enum.GetValues<SwitchAct>())
        {
            app.MapPost($"/{act}", (int? fleets, ServerSwitch server) => fleets < 1 ? Results.BadRequest() : server.TryDo(act, fleets) ? Results.Accepted() : Results.Conflict());
        }
        return app;
    }
}
