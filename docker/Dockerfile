# syntax=docker/dockerfile:1.7-labs
# The containers of a server that is always on (docs/hosting.md): "door" talks to the internet and keeps the accounts, "fleet" runs one
# game server and has no network at all, "panel" is the host's page in the browser, and "switch" turns the server on and off for it. Built from the repository's root: docker compose -f docker/compose.yaml build

FROM ubuntu:24.04 AS game-server
RUN apt-get update && apt-get install -y --no-install-recommends ca-certificates cmake g++-13 git make patch perl xz-utils
# Newer compilers refuse the server's Lua library, sol2
ENV CC=gcc-13 CXX=g++-13 LDFLAGS=-Wl,--copy-dt-needed-entries CPM_SOURCE_CACHE=/cpm
COPY darkspore_server /src
WORKDIR /src
# "libraries" is a folder of the host's. What lies in it is not downloaded: RakNet comes from web.archive.org, which is down at times
RUN --mount=type=cache,target=/cpm --mount=type=cache,target=/build --mount=type=bind,from=libraries,target=/given \
    cp -rn /given/. /cpm/ \
    && cmake . -B /build -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_FLAGS="-Wno-deprecated-declarations -Wno-narrowing" \
    && cmake --build /build --target recap_server --parallel "$(nproc)" \
    && install -D /build/recap_server /out/recap_server

# The page of the panel. Node only makes it: none of this is in a container that runs. No library may run anything of its own while it is installed
FROM node:24-slim AS page
WORKDIR /src/Phylum.Panel.Web
COPY launcher/src/Phylum.Panel.Web/package.json launcher/src/Phylum.Panel.Web/package-lock.json launcher/src/Phylum.Panel.Web/.npmrc ./
RUN npm ci --ignore-scripts --no-audit --no-fund
COPY launcher/src/Phylum.Launcher.Desktop/Assets /src/Phylum.Launcher.Desktop/Assets
COPY launcher/src/Phylum.Panel.Web ./
RUN npm run build

FROM mcr.microsoft.com/dotnet/sdk:10.0-noble AS programs
RUN apt-get update && apt-get install -y --no-install-recommends unzip
COPY launcher /src
WORKDIR /src
RUN ./quic.sh
COPY --from=page /src/Phylum.Panel/wwwroot src/Phylum.Panel/wwwroot
RUN --mount=type=cache,target=/root/.nuget/packages \
    dotnet publish src/Phylum.Server -c Release -r linux-x64 --self-contained -p:DebugType=none -o /out/door \
    && dotnet publish src/Phylum.Fleet -c Release -r linux-x64 --self-contained -p:DebugType=none -o /out/fleet \
    && dotnet publish src/Phylum.Switch -c Release -r linux-x64 --self-contained -p:DebugType=none -o /out/switch \
    && dotnet publish src/Phylum.Panel -c Release -r linux-x64 --self-contained -p:DebugType=none -o /out/panel

FROM ubuntu:24.04 AS base
RUN apt-get update && apt-get install -y --no-install-recommends ca-certificates libnuma1 libssl3t64 libstdc++6 tzdata tzdata-legacy \
    && rm -rf /var/lib/apt/lists/*
# Two users: should somebody get out of a fleet, the files of the door are still not theirs. They share the folder with the door's socket
RUN groupadd -g 10000 phylum \
    && useradd -u 10001 -g phylum -M -d /nonexistent -s /usr/sbin/nologin door \
    && useradd -u 10003 -g phylum -M -d /nonexistent -s /usr/sbin/nologin panel \
    && useradd -u 10002 -g phylum -M -d /nonexistent -s /usr/sbin/nologin fleet \
    && install -d -o door -g phylum -m 750 /run/door /run/desk
ENV DOTNET_EnableDiagnostics=0
LABEL org.opencontainers.image.source=https://github.com/IgnjatRadojicic/Phylum org.opencontainers.image.licenses=GPL-3.0-only

FROM base AS door
COPY --from=programs /out/door /opt/phylum
COPY --chmod=755 docker/prepare.sh /opt/phylum/prepare.sh
RUN ln -s /opt/phylum/phylum-server /usr/local/bin/phylum-server
RUN install -d -o door -g phylum -m 750 /run/phylum /run/phylum/1 /run/phylum/2 /run/phylum/3 /run/phylum/4 /run/phylum/5 /run/phylum/6 /run/phylum/7 /run/phylum/8
ENV PHYLUM_DATA=/var/lib/phylum PHYLUM_FLEETS=/run/phylum PHYLUM_DESK=/run/desk/desk.sock PHYLUM_PICTURES=/pictures
USER door:phylum
ENTRYPOINT ["phylum-server"]
CMD ["run"]

FROM base AS fleet
COPY --from=programs /out/fleet /opt/phylum
COPY --from=game-server /out/recap_server /opt/phylum/server/recap_server
# Without the pages that show art of the game: nobody needs them here
COPY --exclude=www/static/assets --exclude=www/static/bootstrap --exclude=www/static/web/sporelabsgame/register --exclude=serverdata darkspore_server/res/data /opt/phylum/server/data
ENV PHYLUM_DATA=/var/lib/phylum PHYLUM_DOOR=/run/door/door.sock PHYLUM_GAME_DATA=/game-data
USER fleet:phylum
ENTRYPOINT ["/opt/phylum/phylum-fleet"]

FROM base AS panel
COPY --from=programs /out/panel /opt/phylum
RUN ln -s /opt/phylum/phylum-panel /usr/local/bin/phylum-panel
ENV PHYLUM_PANEL_DATA=/var/lib/panel PHYLUM_PANEL_KEYS=/var/lib/panel-keys PHYLUM_PANEL_ADDRESS=0.0.0.0
USER panel:phylum
ENTRYPOINT ["phylum-panel"]

FROM base AS switch
COPY --from=programs /out/switch /opt/phylum
RUN install -d -g phylum -m 750 /run/switch
ENTRYPOINT ["/opt/phylum/phylum-switch"]
