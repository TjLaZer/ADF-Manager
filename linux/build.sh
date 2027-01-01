#!/bin/bash
# Builds linux/ADFManager (or $OUT). Needs g++, Qt 5 or 6 with its development files, and zlib:
#   Debian, Ubuntu, Mint: sudo apt install g++ qtbase5-dev zlib1g-dev     Fedora: sudo dnf install gcc-c++ qt5-qtbase-devel zlib-devel     Arch: sudo pacman -S gcc qt5-base zlib
set -e; cd "$(dirname "$0")/.."; OUT="${OUT:-linux/ADFManager}"; export CC="${CC:-gcc}" CXX="${CXX:-g++}"
if [ -z "$QTF" ]; then for q in Qt5Widgets Qt6Widgets; do if pkg-config --exists $q 2>/dev/null; then QTF="$(pkg-config --cflags $q)"; QTL="$(pkg-config --libs $q)"; break; fi; done; fi
[ -n "$QTF" ] || { echo "Qt was not found. See the top of this file for what to install."; exit 1; }
export T="${T:-$(mktemp -d)}"; mkdir -p "$T"; export QTF XF FLAGS="-O2 -g0 -w -fPIC -ffunction-sections -fdata-sections -DCAPSTONE_HAS_M68K -DCAPSTONE_USE_SYS_DYN_MEM -Isrc -Imac -Isrc/third/capstone/include -Isrc/third/capstone -Isrc/third/lhasa -Isrc/third/lhasa/public -Isrc/third/ancient/api -Isrc/third/ancient/api/ancient -Isrc/third/ancient/src"
cat > "$T/one.sh" <<'X'
o="$T/$(echo "$1" | tr / _).o"; [ "$o" -nt "$1" ] && [ -z "$ALL" ] && case "$1" in src/third*) exit 0;; esac
case "$1" in *.c) $CC $XF $FLAGS -c "$1" -o "$o";; *) $CXX -std=c++17 $XF $XXF $FLAGS -DHOST_NAME='"computer"' $QTF -c "$1" -o "$o";; esac || { echo "Failed: $1"; exit 1; }
X
{ find src/third -name '*.c' -o -name '*.cpp' | grep -v -e lh_new_decoder.c -e tree_decode.c -e pma_common.c -e bit_stream_reader.c -e lha_arch_win32.c; ls src/adf.cpp src/crunch.cpp src/formats.cpp src/basic.cpp src/imploder.cpp src/icon.cpp src/picture.cpp mac/core.cpp mac/lha_arch_unix.c linux/*.cpp; } | xargs -P "$(nproc)" -n 1 bash "$T/one.sh"
$CXX $XF $LF -Wl,--gc-sections -s "$T"/*.o $QTL ${ZL:--lz} ${PT:--lpthread} -o "$OUT"; echo "Done: $OUT"
