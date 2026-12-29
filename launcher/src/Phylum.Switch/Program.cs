using Phylum.Switch;

// Holds the right to Docker for the panel, which gets only these four words from it. No network: the panel reaches it through a socket
// that is a file.
var place = Environment.GetEnvironmentVariable("PHYLUM_SWITCH") is { Length: > 0 } switchPlace ? switchPlace : "/run/switch/switch.sock";
using var docker = new Docker(Environment.GetEnvironmentVariable("PHYLUM_DOCKER") is { Length: > 0 } dockerPlace ? dockerPlace : "/var/run/docker.sock");
string? project;
try
{
    // Inside a container, the computer's name is the container's number. So nobody has to say which project is ours, and nobody can say it wrong
    project = Environment.GetEnvironmentVariable("PHYLUM_PROJECT") is { Length: > 0 } given ? given : await docker.ProjectOfAsync(Environment.MachineName, default);
}
catch (HttpRequestException fault)
{
    Console.Error.WriteLine($"Docker does not answer: {fault.GetBaseException().Message}");
    return 1;
}
if (project is null)
{
    Console.Error.WriteLine("This is no container of a compose project.");
    return 1;
}
await SwitchProgram.Build(place, docker, project).RunAsync();
return 0;
