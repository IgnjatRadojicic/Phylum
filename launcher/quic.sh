#!/usr/bin/env bash
# Gets Microsoft's MsQuic, which encrypts the connection between two launchers, for Windows and Linux: quic.sh
# From Microsoft's own servers, checked against the sums below. Goes to vendor/msquic/bin, which is not in git.
set -e
cd "$(dirname "$0")/vendor/msquic"
version=2.6.5
windows=60b524e059bd6be05838171866f3da9f8b16746fbb4d07688836ee113415c20a
linux=9f11c1ec49c1b34a562ff7987a10bc35968ff3462b7d3e1bbceec654b2335f02
[ -s bin/phylum-quic.dll ] && [ -s bin/libphylum-quic.so ] && [ "$(cat bin/version 2>/dev/null)" = "$version" ] && exit 0
files="$(mktemp -d)"
trap 'rm -rf "$files"' EXIT
curl -fsSL -o "$files/windows.zip" "https://api.nuget.org/v3-flatcontainer/microsoft.native.quic.msquic.openssl/$version/microsoft.native.quic.msquic.openssl.$version.nupkg"
curl -fsSL -o "$files/linux.deb" "https://packages.microsoft.com/debian/13/prod/pool/main/libm/libmsquic/libmsquic_${version}_amd64.deb"
echo "$windows  $files/windows.zip
$linux  $files/linux.deb" | sha256sum -c --quiet
mkdir -p bin
unzip -p "$files/windows.zip" build/native/bin/x64/msquic.dll > bin/phylum-quic.dll
dpkg-deb --fsys-tarfile "$files/linux.deb" | tar -xO "./usr/lib/x86_64-linux-gnu/libmsquic.so.$version" > bin/libphylum-quic.so
echo "$version" > bin/version
