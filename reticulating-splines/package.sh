#!/bin/bash
# Build the zip that players download. usage: package.sh OUTPUT_FOLDER
set -euo pipefail
mkdir -p "$1"; out=$(cd "$1" && pwd); cd "$(dirname "$0")"
version=$(sed -n 's/^SimTilt \([0-9.]*\) for.*/\1/p' "addon/SimTilt/SimTilt ReadMe.txt"); zip="$out/SimTilt $version for Reticulating Splines.zip"; rm -f "$zip"
(cd addon && python3 -m zipfile -c "$zip" override.cfg SimTilt); python3 -m zipfile -l "$zip"
