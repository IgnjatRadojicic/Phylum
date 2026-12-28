# What Docker is

Docker runs a program together with everything that it needs, separated from the rest of your computer. Imagine that you give a friend your program and it fails, because their system has another version of a library. With Docker you hand over the program and the right system around it.

Four words come up all the time:

- An image is a template, for example an Ubuntu with our compiler installed. It does not change.
- A container is a running copy of an image. You can delete it and start a new one at any time.
- A Dockerfile is the recipe for an image, written as a text file.
- A volume connects a folder of your computer with a folder in the container, so that files survive when the container is deleted.

A container is not a complete virtual computer. It shares the kernel, which is the core of the operating system, with your Linux. This is why it starts in about a second. On Windows, Docker Desktop runs a small Linux in the background for it.

# Our Dockerfile

This is the important part of the file in our repository:

    FROM ubuntu:noble
    RUN apt-get update
    RUN apt-get -y install g++-13
    RUN apt-get -y install cmake libfindbin-libs-perl
    WORKDIR /recap
    ENTRYPOINT [ "sh", "./docker_build_and_run_server.sh" ]

FROM chooses the image that we start from. Each RUN executes a command while the image is built, and Docker stores the result as a layer. If you change a line further down, the layers above it are used again, so you do not have to wait for the compiler to be installed each time. WORKDIR is the folder in which the container starts, and ENTRYPOINT is the command that it runs.

You may wonder where the code of the server is. It is not in the image. We connect the folder when we start the container, so you can edit a file on your computer and build it in the container.

# Starting it

    docker compose build
    ./docker_run.sh

The first command builds the image. The second one contains this line:

    docker run -v "$(pwd)"/darkspore_server:/recap -P --network=host -it recap-server

- The part after -v is the volume. The folder darkspore_server appears as /recap in the container.
- With --network=host, the container uses the network of your computer directly.
- With -it you see the output and can stop the server with Ctrl+C.

## Why it needs --network=host

Normally a container has a network of its own, and you open single ports with -p. Our server only listens on 127.0.0.1, an address that means "this computer". Inside a container with its own network, "this computer" is the container, so the game outside could never reach the server. With --network=host, both mean the same.

The server also needs files from your copy of the game and the tools that unpack them. The container looks for the game in darkspore_server/darkspore and for the tools in darkspore_server/modules.

# Do you need Docker for Phylum?

No. Players never need it, and the finished versions on GitHub are built without it. It helps if you want to build the server on a system that does not have the right compiler. The container came with ReCap, and we normally build without it, so please tell us if something in it is out of date.

One more thing to know if you run other containers on a Linux server. Docker writes its own rules into the firewall. A port that you open with -p can often be reached from outside, although ufw says that it is blocked. If only your own computer should reach it, put the address in front:

    docker run -p 127.0.0.1:8080:80 nginx

# Trying it

    docker run --rm -it ubuntu:noble bash

You are now in a fresh Ubuntu. Install something, delete a few files, then type exit. Because of --rm, the container is deleted, and your own system has not changed.

[Docker's own introduction](https://docs.docker.com/get-started/)
