#!/bin/bash
# Cross-build the 32-bit plugin. Needs g++-mingw-w64-i686.
set -euo pipefail
cd "$(dirname "$0")"; out=${1:-build}; mkdir -p "$out"
{ printf 'static char const kLens[] = R"HLSL('; cat src/lens.hlsl; printf ')HLSL";\n'; } > "$out/lens_hlsl.h"
cxx=i686-w64-mingw32-g++-posix; command -v $cxx >/dev/null || cxx=i686-w64-mingw32-g++
I=${IMGUI_DIR:-/opt/imgui}; objects=()
for f in imgui imgui_draw imgui_tables imgui_widgets backends/imgui_impl_dx11 backends/imgui_impl_win32; do
  o="$out/$(basename "$f").o"; objects+=("$o")
  [ -f "$o" ] || $cxx -std=c++20 -O2 -DIMGUI_IMPL_WIN32_DISABLE_GAMEPAD -DIMGUI_DISABLE_DEMO_WINDOWS -I"$I" -I"$I/backends" -c "$I/$f.cpp" -o "$o" &
done; wait
$cxx -std=c++20 -O2 -Wall -Wextra -Wno-missing-field-initializers -Wno-unknown-pragmas -static -shared -s -I"$out" -isystem "$I" -isystem "$I/backends" ${SIMTILT_FLAGS:-} src/plugin.cpp src/art.s "${objects[@]}" -o "$out/SimTilt.dll" -ld3dcompiler_47 -ldxguid -ldwmapi -lgdi32 -limm32 -Wl,--kill-at -Wl,--dynamicbase -Wl,--nxcompat
i686-w64-mingw32-objdump -p "$out/SimTilt.dll" | grep -E "DLL Name|GZDll|SimTiltTest"
