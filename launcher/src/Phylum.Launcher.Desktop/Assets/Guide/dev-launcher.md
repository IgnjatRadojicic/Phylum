# The parts of the launcher

The launcher is written in C# with .NET 10. The window is made with Avalonia, a framework that looks the same on Windows and Linux. The code is split into several projects, and each one may only use those that are further inside.

- Domain contains the rules that need nothing else, such as what a valid profile name is or how an invitation code is built.
- Application contains what the launcher can do, for example "start the game" or "join a friend". It describes what it needs from outside as interfaces.
- Infrastructure does the work with files, processes and the network, and it implements these interfaces.
- Windows and Linux contain the little that differs between the systems, such as where Steam is installed.
- Quic contains the encrypted connection.
- Desktop contains the pages that you see, and it puts all the parts together at the start.

This is often called clean architecture. We use it because the rules can be tested without a window, a network or a game. It costs a few more files, so it is not worth it for a very small program.

# Pages and view models

A page consists of two parts. The view describes how it looks, in a file with the ending .axaml. The view model is a normal C# class with the data and commands of the page. The view is connected to it with bindings:

    <TextBlock Text="{Binding Name}" />
    <Button Content="Play" Command="{Binding PlayCommand}" />

When Name changes in the view model, the text on the page changes as well. This pattern is called MVVM. The library CommunityToolkit.Mvvm writes the repetitive code, so a property needs only one attribute:

    [ObservableProperty]
    public partial string Name { get; set; }

# Starting the game

1. The launcher checks that the data for the server is there and up to date.
2. It looks for free ports, because another program might use one of ours.
3. It starts the server as its own process and waits until it answers.
4. It starts PhylumStart.exe, which starts Darkspore with the helper. On Linux, this runs in Proton, the version of Wine that Steam uses to run Windows games.
5. When the game asks to sign in, the launcher makes a ticket.
6. When the game is closed, it tells the server to stop and waits until your progress is saved.

The last step looks simple, but the order matters. If the launcher ended the server at once, the last minutes of your game could be lost.

# Writing a file safely

If the computer loses power while a file is being written, you may be left with half a file. For your progress, this would be the worst case. The launcher therefore writes the new version beside the old one and gives it the right name only when it is complete. At any moment, there is one good version on the disk.

# This guide

The texts of this guide are Markdown files in Assets/Guide, and GuideText.cs turns them into what you see. Heroes, abilities, enemies and maps are read from your copy of the game when you open the page, which takes less than a second.

# Updates

The launcher uses Velopack to install and update itself. It asks GitHub for a newer version, downloads only what has changed if possible, and offers to restart.

[The documentation of Avalonia](https://docs.avaloniaui.net/)

[Learning C#](https://learn.microsoft.com/dotnet/csharp/)
