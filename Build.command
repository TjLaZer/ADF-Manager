#!/bin/sh
# Builds "ADF Manager.app" on a Mac. Needs Apple's free Command Line Tools.
cd "$(dirname "$0")" || exit 1
echo "ADF Manager for the Mac"; echo
if ! xcode-select -p >/dev/null 2>&1; then
  echo "Apple's free Command Line Tools are needed first."; echo "A window is opening: choose Install, wait until it is done, then run this again."
  xcode-select --install; exit 1
fi
T="$(mktemp -d /tmp/adfbuild.XXXXXX)" || exit 1; trap 'rm -rf "$T"' EXIT
echo 'int main(void) { return 0; }' > "$T/t.c"; ARCH=""
for v in 10.14 10.15 11.0 12.0 13.0; do
  ARCH=""; for a in x86_64 arm64; do clang -arch $a -mmacosx-version-min=$v "$T/t.c" -framework Cocoa -o "$T/t" >/dev/null 2>&1 && ARCH="$ARCH -arch $a"; done
  [ -n "$ARCH" ] && MIN=$v && break
done
if [ -z "$ARCH" ]; then echo "The compiler could not build a test program. This is what it said:"; clang "$T/t.c" -framework Cocoa -o "$T/t"; exit 1; fi
case "$ARCH" in *x86_64*arm64*) echo "Building for Intel and Apple Silicon.";; *x86_64*) echo "Building for Intel Macs. (These tools are too old to build for Apple Silicon as well.)";; *) echo "Building for Apple Silicon.";; esac
echo "This takes a minute or two..."
export T FLAGS="$ARCH -mmacosx-version-min=$MIN -Os -w -DPicture=AmiPicture -DCAPSTONE_HAS_M68K -DCAPSTONE_USE_SYS_DYN_MEM -Isrc -Imac -Isrc/third/capstone/include -Isrc/third/capstone -Isrc/third/lhasa -Isrc/third/lhasa/public -Isrc/third/ancient/api -Isrc/third/ancient/api/ancient -Isrc/third/ancient/src"
cat > "$T/one.sh" <<'X'
o="$T/$(echo "$1" | tr / _).o"
case "$1" in *.c) c="clang";; *) c="clang++ -std=c++17";; esac
$c $FLAGS -ferror-limit=0 -fno-caret-diagnostics -c "$1" -o "$o" 2> "$o.log" || { cat "$o.log"; echo "Failed: $1"; exit 1; }
X
{ find src/third -name '*.c' -o -name '*.cpp' | grep -v -e lh_new_decoder.c -e tree_decode.c -e pma_common.c -e bit_stream_reader.c -e lha_arch_win32.c; ls src/adf.cpp src/crunch.cpp src/formats.cpp src/basic.cpp src/imploder.cpp src/icon.cpp src/picture.cpp mac/*.c mac/*.cpp mac/*.mm; } | xargs -P "$(sysctl -n hw.ncpu 2>/dev/null || echo 4)" -n 1 sh "$T/one.sh" > "$T/log" 2>&1
if [ $? -ne 0 ]; then cp "$T/log" build-log.txt; grep -E "error:|Failed" "$T/log" | head -40; echo; echo "It did not build. Please send the file build-log.txt from this folder to Claude."; exit 1; fi; rm -f build-log.txt
A="$T/ADF Manager.app"; mkdir -p "$A/Contents/MacOS" "$A/Contents/Resources"
if ! clang++ $ARCH -mmacosx-version-min=$MIN "$T"/*.o -framework Cocoa -lz -o "$A/Contents/MacOS/ADFManager" 2> "$T/log"; then cp "$T/log" build-log.txt; cat "$T/log"; echo; echo "It did not link. Please send the file build-log.txt from this folder to Claude."; exit 1; fi
cp mac/res/*.png mac/res/app.icns LICENSES.txt "$A/Contents/Resources/"; V=$(sed -n 's/.*VERSION "\(.*\)".*/\1/p' mac/version.h); sed -e "s/@VERSION@/$V/g" -e "s/@MIN@/$MIN/" mac/Info.plist > "$A/Contents/Info.plist"
codesign --force -s - "$A" >/dev/null 2>&1
rm -rf "ADF Manager.app"; mv "$A" . || exit 1
echo; echo "Done: ADF Manager.app is in this folder. Drag it to Applications if you like."; [ -n "$ADF_NO_OPEN" ] || open -R "ADF Manager.app"
