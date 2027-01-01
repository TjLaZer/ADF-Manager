#!/bin/bash
# Builds "ADF Manager.app" for Intel and Apple Silicon without a Mac, on Linux.
# Needs: pip install ziglang, llvm-lipo, and rcodesign (github.com/indygreg/apple-platform-rs).
# On a Mac, use Build.command instead.
set -e; cd "$(dirname "$0")/../.."; X=mac/cross; B=${B:-/tmp/adfm_mac}; APP="$B/ADF Manager.app"; T=src/third; mkdir -p "$B"
export FLAGS="-Os -w -DPicture=AmiPicture -DCAPSTONE_HAS_M68K -DCAPSTONE_USE_SYS_DYN_MEM -I$X -Isrc -Imac -I$T/capstone/include -I$T/capstone -I$T/lhasa -I$T/lhasa/public -I$T/ancient/api -I$T/ancient/api/ancient -I$T/ancient/src"
FILES="$(find $T -name '*.c' -o -name '*.cpp' | grep -v -e lh_new_decoder.c -e tree_decode.c -e pma_common.c -e bit_stream_reader.c -e lha_arch_win32.c) $(ls src/{adf,basic,crunch,formats,icon,imploder,picture}.cpp mac/*.c mac/cross/compat.c mac/*.cpp mac/*.mm)"; BIN=""
comp() { o="$O/$(echo "$1" | tr '/.' '__').o"; case "$1" in *.c) python3 -m ziglang cc -target $Z $FLAGS -c "$1" -o "$o";; *) python3 -m ziglang c++ -std=c++17 -target $Z $FLAGS -c "$1" -o "$o";; esac; }; export -f comp
for a in x86_64 arm64; do
  export O=$B/$a; rm -rf "$O"; mkdir -p "$O"; [ $a = arm64 ] && export Z=aarch64-macos.11.0 || export Z=x86_64-macos.10.14
  printf '%s\n' $FILES | xargs -P "$(nproc)" -I{} bash -c 'comp {}'
  python3 -m ziglang c++ -target $Z -Os "$O"/*.o -o "$B/bin_$a" -F "$PWD/$X/stubs" -L "$PWD/$X/stubs" -Wl,-undefined,dynamic_lookup -s -framework AppKit -framework Foundation -framework CoreFoundation -lobjc -lz
  python3 $X/fixsdk.py "$B/bin_$a"; BIN="$BIN $B/bin_$a"
done
rm -rf "$APP"; mkdir -p "$APP/Contents/MacOS" "$APP/Contents/Resources"; printf 'APPL????' > "$APP/Contents/PkgInfo"; cp mac/res/*.png mac/res/app.icns LICENSES.txt "$APP/Contents/Resources/"
V=$(sed -n 's/.*VERSION "\(.*\)".*/\1/p' mac/version.h); sed -e "s/@VERSION@/$V/g" -e "s/@MIN@/10.14/" mac/Info.plist > "$APP/Contents/Info.plist"
${LIPO:-llvm-lipo-18} -create $BIN -output "$APP/Contents/MacOS/ADFManager"; chmod +x "$APP/Contents/MacOS/ADFManager"; ${RCODESIGN:-rcodesign} sign "$APP" 2>&1 | tail -1; ls -l "$APP/Contents/MacOS/ADFManager"
