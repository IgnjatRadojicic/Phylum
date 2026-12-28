#!/usr/bin/env bash
# Gets Microsoft's MsQuic, which encrypts the connection between two launchers: quic.sh
# On Linux for Windows and Linux, since the release is packed there. On Windows (Git Bash) only for Windows.
# From Microsoft's own servers, checked against the sums below. Goes to vendor/msquic/bin, which is not in git.
set -e
cd "$(dirname "$0")/vendor/msquic"
version=2.6.5
windows=60b524e059bd6be05838171866f3da9f8b16746fbb4d07688836ee113415c20a
linux=9f11c1ec49c1b34a562ff7987a10bc35968ff3462b7d3e1bbceec654b2335f02
case "$(uname -s)" in MINGW* | MSYS* | CYGWIN*) needs_linux= ;; *) needs_linux=1 ;; esac
[ -s bin/phylum-quic.dll ] && { [ -z "$needs_linux" ] || [ -s bin/libphylum-quic.so ]; } && [ "$(cat bin/version 2>/dev/null)" = "$version" ] && exit 0
files="$(mktemp -d)"
trap 'rm -rf "$files"' EXIT
mkdir -p bin
curl -fsSL -o "$files/windows.zip" "https://api.nuget.org/v3-flatcontainer/microsoft.native.quic.msquic.openssl/$version/microsoft.native.quic.msquic.openssl.$version.nupkg"
echo "$windows  $files/windows.zip" | sha256sum -c --quiet
inside=build/native/bin/x64/msquic.dll
if command -v unzip > /dev/null; then
	unzip -p "$files/windows.zip" "$inside" > bin/phylum-quic.dll
else  # A small Git Bash has none, but Windows' own tar reads zip files
	"$(cygpath "$SYSTEMROOT")/System32/tar.exe" -xOf "$(cygpath -w "$files/windows.zip")" "$inside" > bin/phylum-quic.dll
fi
if [ -n "$needs_linux" ]; then
	curl -fsSL -o "$files/linux.deb" "https://packages.microsoft.com/debian/13/prod/pool/main/libm/libmsquic/libmsquic_${version}_amd64.deb"
	echo "$linux  $files/linux.deb" | sha256sum -c --quiet
	dpkg-deb --fsys-tarfile "$files/linux.deb" | tar -xO "./usr/lib/x86_64-linux-gnu/libmsquic.so.$version" > bin/libphylum-quic.so
fi
echo "$version" > bin/version
