#!/bin/sh
# Builds ADFManager.exe with MinGW-w64 (needs zlib). third/ holds the open-source libraries it uses.
# On Windows, MSYS2's MINGW32 shell works too: run it as  P= sh build.sh
P=${P-i686-w64-mingw32-}
C="-Os -w -ffunction-sections -fdata-sections -DCAPSTONE_HAS_M68K -DCAPSTONE_USE_SYS_DYN_MEM -Ithird/capstone/include -Ithird/capstone -Ithird/lhasa -Ithird/lhasa/public -Ithird/ancient/api -Ithird/ancient/api/ancient -Ithird/ancient/src"
mkdir -p obj
if [ ! -f obj/libthird.a ]; then
  for f in $(find third -name '*.c' -o -name '*.cpp'); do
    case $f in */lh_new_decoder.c|*/tree_decode.c|*/pma_common.c|*/bit_stream_reader.c) continue;; *.c) X="${P}gcc";; *) X="${P}g++ -std=c++17";; esac
    $X $C -c $f -o obj/$(echo $f | tr / _).o || exit 1
  done
  ${P}ar rcs obj/libthird.a obj/third_*.o
fi
${P}windres app.rc -O coff -o obj/app.res && ${P}g++ -std=c++17 -O2 -g1 -municode -DUNICODE -D_UNICODE -mwindows -static -Wall -Wno-misleading-indentation -Wno-missing-field-initializers -Wl,--gc-sections \
 -Ithird/ancient/api -Ithird/lhasa/public -Ithird/capstone/include main.cpp editors.cpp view.cpp formats.cpp basic.cpp imploder.cpp icon.cpp iconed.cpp safety.cpp adf.cpp crunch.cpp picture.cpp pictui.cpp floppy.cpp floppyui.cpp obj/app.res obj/libthird.a -o obj/ADFManager-debug.exe -lgdiplus -lmsimg32 -lcomctl32 -lcomdlg32 -lole32 -luuid -lshell32 -lgdi32 -lwinmm -lsetupapi -lz && ${P}strip -o ../ADFManager.exe obj/ADFManager-debug.exe
