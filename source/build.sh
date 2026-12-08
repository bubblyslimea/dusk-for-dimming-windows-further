#!/usr/bin/env sh
set -eu
cd "$(dirname "$0")"
prefix="${CROSS:-x86_64-w64-mingw32-}"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
"${prefix}windres" --preprocessor="${prefix}gcc" --preprocessor-arg=-E --preprocessor-arg=-xc --preprocessor-arg=-DRC_INVOKED Dusk.rc -O coff -o "$tmp/res.o"
# Keep the PE subsystem at 6.2 with this MinGW-w64 runtime. The application
# still uses the Windows 10 API and its PerMonitorV2 manifest.
"${prefix}g++" -std=c++17 -Os -Wall -Wextra -Wpedantic -Werror -municode -mwindows -static -s -fno-exceptions -fno-rtti -ffunction-sections -fdata-sections -finput-charset=UTF-8 -fexec-charset=UTF-8 -fno-ident -Wl,--gc-sections,--no-insert-timestamp,--dynamicbase,--nxcompat,--high-entropy-va,--subsystem,windows:6.2 -o "$tmp/Dusk.exe" Dusk.cpp "$tmp/res.o" -lcomctl32 -lshell32 -ldwmapi -lgdiplus -lgdi32 -luser32 -lole32 -luuid
python3 tests/check_image.py "$tmp/Dusk.exe"
mkdir -p ../out
cp "$tmp/Dusk.exe" ../out/Dusk.exe
