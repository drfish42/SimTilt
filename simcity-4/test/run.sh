#!/bin/bash
# Needs GZCOM_INCLUDE (gzcom-dll headers), IMGUI_DIR and clang.
# Build the plugin and stand-ins, then run them under Wine with a private display.
set -euo pipefail
cd "$(dirname "$0")"; T=${1:-/tmp/sc4t}; rm -rf "$T"; mkdir -p "$T/Plugins"
SIMTILT_FLAGS=-DSIMTILT_TEST ../build.sh "$T/b" >/dev/null; cp "$T/b/SimTilt.dll" "$T/Plugins/"
X=i686-w64-mingw32-g++-posix
$X -std=c++20 -O2 -static -shared fake_driver.cpp -o "$T/SCD3D11.dll" -Wl,--kill-at
./game_ui.sh "${GZCOM_INCLUDE:?path to gzcom-dll/include}" "$T/game_ui.obj"
cp ../package/SimTilt.dat "$T/"
$X -std=c++20 -O2 -static host.cpp ui_host.cpp "$T/game_ui.obj" -o "$T/host.exe" -ld3d11 -ldxgi -ld3dcompiler_47 -ldxguid
cd "$T"; export WINEDEBUG=-all WINEPREFIX=${WINEPREFIX:-/tmp/wp} LIBGL_ALWAYS_SOFTWARE=1
for p in 30 45; do echo "== pitch $p"; xvfb-run -a -s "-screen 0 1800x800x24" wine host.exe $p p$p "" ${CLICK:-} 2>/dev/null; cat Plugins/SimTilt.log; cat Plugins/SimTilt.ini; done
echo "== without SimTilt.dat, plain panel"; NO_DAT=1 xvfb-run -a -s "-screen 0 1800x800x24" wine host.exe 30 plain "" ${CLICK:-} 2>/dev/null; cat Plugins/SimTilt.log
