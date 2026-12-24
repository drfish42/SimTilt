#!/bin/bash
# Compile game_ui.cpp with the MSVC class layout. usage: game_ui.sh GZCOM_INCLUDE OUTPUT.obj
set -euo pipefail
cd "$(dirname "$0")"; T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; mkdir "$T/std" "$T/gz"; cp "$1"/*.h "$T/gz/"
echo '#pragma once
typedef signed char int8_t;typedef unsigned char uint8_t;typedef short int16_t;typedef unsigned short uint16_t;typedef int int32_t;typedef unsigned uint32_t;typedef long long int64_t;typedef unsigned long long uint64_t;typedef int intptr_t;typedef unsigned uintptr_t;typedef unsigned size_t;
namespace std{template<class B,class D>struct is_base_of{static constexpr bool value=__is_base_of(B,D);};template<class T>class list{};template<class T>class vector{};template<class T>constexpr bool is_trivially_copyable_v=__is_trivially_copyable(T);template<class T>constexpr bool is_trivially_default_constructible_v=__is_trivially_constructible(T);template<class T>constexpr bool is_standard_layout_v=__is_standard_layout(T);}
class cRZColor{unsigned v;};' > "$T/std/cstdint"
for f in cstddef string stdint.h utility type_traits stddef.h list vector map string_view memory; do echo '#include <cstdint>' > "$T/std/$f"; done
sed -i -E 's/^(\s*virtual .*\)\s*(const)?)\s*= 0;/\1 { unexpected(__FILE__, __LINE__); __builtin_unreachable(); }/' "$T"/gz/*.h
echo "class cIGZFrameWork; cIGZFrameWork* RZGetFrameWork();" > "$T/gz/cRZCOMDllDirector.h"
grep -E "cIGZUIScriptServicePtr;|cISC4AppPtr;" "$1/GZServPtrs.h" > "$T/gz/ids.h"
clang++ -target i686-pc-windows-msvc -std=c++17 -O1 -fno-rtti -fno-exceptions -fms-extensions -mno-sse2 -nostdinc++ -nostdlibinc -Wno-everything -I"$T/std" -I"$T/gz" -c game_ui.cpp -o "$2"
