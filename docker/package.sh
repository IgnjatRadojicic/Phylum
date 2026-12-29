#!/usr/bin/env bash
# package.sh VERSION OUT_FOLDER door=IMAGE fleet=IMAGE panel=IMAGE switch=IMAGE: the small file that a host downloads. Each IMAGE is named by its
# fingerprint, such as ghcr.io/.../phylum-door@sha256:..., so that whoever has the file gets exactly these programs and no others.
set -euo pipefail
version="$1" out="$(mkdir -p "$2" && cd "$2" && pwd)"; shift 2
cd "$(dirname "$0")"
work="$(mktemp -d)"; trap 'rm -rf "$work"' EXIT
to="$work/phylum-server"; mkdir "$to"
cp package/setup.sh package/README.txt Caddyfile ../LICENSE ../LICENSES.md "$to/"
echo "$version" > "$to/VERSION"
names=()
for one in "$@"; do names+=(-e "s#^\( *image: \)phylum-${one%%=*}:\${VERSION:-latest}\$#\1${one#*=}#"); done
# Without what only a build needs
sed "${names[@]}" -e '/^ *build: {/d' compose.yaml > "$to/compose.yaml"
if grep -nE 'phylum-[a-z]+:\$\{VERSION|build:' "$to/compose.yaml"; then echo "Some image has no name yet" >&2; exit 1; fi
tar -C "$work" --owner=0 --group=0 --sort=name -czf "$out/phylum-server-$version.tar.gz" phylum-server
echo "$out/phylum-server-$version.tar.gz"
