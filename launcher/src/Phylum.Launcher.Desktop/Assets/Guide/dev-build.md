# Getting the code

The code is kept with Git, which remembers every version of every file. You download the whole history once and can then try things without breaking anything for others.

    git clone https://github.com/IgnjatRadojicic/Phylum
    cd Phylum
    git switch -c my-change

The last line makes a branch, which is your own line of versions beside the main one. When your change is ready, you push the branch to your copy on GitHub and open a pull request.

# Building the server

A C++ program is built in two steps. The compiler turns each source file into machine code, and the linker joins the results into one program. Our server has several hundred source files, so another tool keeps track of them. This tool is CMake. It reads CMakeLists.txt, looks at your system and writes the instructions for the build.

On Ubuntu:

    sudo apt install g++-13 cmake libfindbin-libs-perl build-essential
    cd darkspore_server
    ./build.sh

On Windows you do not have to install Visual Studio. The first script downloads the compiler, which takes about 3 GB.

    cd scripts\windows
    .\setup-tools.ps1 -AcceptMsvcLicense
    .\build.ps1

The first build takes long, because the libraries are built as well. After that only the files that you changed are compiled again.

## Where the libraries come from

We do not keep other people's libraries in our repository. CMakeLists.txt names each one with its exact version, and a small add-on for CMake called CPM downloads them. For some of them it also contains a checksum. If the download has changed since we wrote it down, the build stops.

- Boost.Asio does the network connections.
- OpenSSL does the encryption that the game expects.
- RakNet carries the levels.
- Lua 5.1 and sol2 run the game's scripts.
- pugixml and RapidJSON read and write files.

# Building the launcher

You need the .NET 10 SDK, which contains the C# compiler. In the folder launcher:

    ./quic.sh
    dotnet build Phylum.Launcher.slnx

The first line downloads Microsoft's library for the connection between friends and checks it. On Windows you can run it in Git Bash. In the launcher, every warning counts as an error, so a build that passes has none.

[Get .NET](https://dotnet.microsoft.com/download)

[The CMake tutorial](https://cmake.org/cmake/help/latest/guide/tutorial/index.html)
