#!/bin/bash
# Build the zip that players download. usage: package.sh OUTPUT_FOLDER   (needs Docker)
set -euo pipefail
mkdir -p "$1"; out=$(cd "$1" && pwd); cd "$(dirname "$0")"; work=$(mktemp -d); trap 'rm -rf "$work"' EXIT
docker build -t simtilt-sc4 - < Dockerfile
mkdir "$work/build" "$work/zip"
docker run --rm --network none --user "$(id -u):$(id -g)" -v "$PWD:/src:ro" -v "$work/build:/out" simtilt-sc4 /src/build.sh /out
cp package/SimTilt.dat "$work/build/SimTilt.dll" "$work/zip/"
{ cat "package/SimTilt ReadMe.txt"; printf '\r\n\r\nDear ImGui license\r\n\r\n'; docker run --rm --network none simtilt-sc4 cat /opt/imgui/LICENSE.txt; } > "$work/zip/SimTilt ReadMe.txt"
version=$(sed -n 's/^SimTilt \([0-9.]*\) for.*/\1/p' "package/SimTilt ReadMe.txt"); zip="$out/SimTilt $version for SimCity 4.zip"; rm -f "$zip"
(cd "$work/zip" && python3 -m zipfile -c "$zip" SimTilt.dll SimTilt.dat "SimTilt ReadMe.txt"); python3 -m zipfile -l "$zip"
