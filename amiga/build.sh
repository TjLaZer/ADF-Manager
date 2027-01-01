#!/bin/bash
# Builds ADF Manager for the Amiga. Needs a GCC 13 for m68k-elf with newlib (see sdk/toolchain.txt), and python3.
set -e; cd "$(dirname "$0")"; export PATH="${M68K:-/opt/m68k}/bin:$PATH" O="${O:-/tmp/adfm_amiga}"; mkdir -p "$O"; export CPU="${CPU:-68000}"
export F="-m$CPU -Os -fomit-frame-pointer -ffunction-sections -fdata-sections -fno-common -w -DAMIGA -include sdk/ints.h -Isdk/include -I. -I../src -I../src/third/capstone/include -I../src/third/capstone -I../src/third/lhasa -I../src/third/lhasa/public -I../src/third/ancient/api -I../src/third/ancient/api/ancient -I../src/third/ancient/src -I/opt/m68k/zlib -DCAPSTONE_HAS_M68K -DCAPSTONE_USE_SYS_DYN_MEM $D"
export ONE="$O/one.sh"; cat > "$ONE" <<'X'
o="$O/$(echo "$1" | sed 's|\.\./||g' | tr / _).o"; [ "$o" -nt "$1" ] && case "$1" in *third*|/opt*) exit 0;; esac
case "$1" in *.s) m68k-elf-as --register-prefix-optional -m68000 "$1" -o "$o";; *.c) m68k-elf-gcc $F -std=gnu17 -c "$1" -o "$o";; *) m68k-elf-g++ $F -std=c++17 -fpermissive -fno-strict-aliasing -fno-threadsafe-statics-dummy -c "$1" -o "$o";; esac || { echo "Failed: $1"; exit 1; }
X
sed -i 's/-dummy//' "$O/one.sh"
part() { out="$1"; shift; printf '%s\n' "$@" | xargs -P "$(nproc)" -n 1 bash "$ONE"; objs=""; for f in "$@"; do objs="$objs $O/$(echo "$f" | sed 's|\.\./||g' | tr / _).o"; done; for n in 1 2; do m68k-elf-g++ -m68000 -nostartfiles -Wl,--gc-sections,-T,link.ld,-e,_start,-Map,"$O/$out.map" $([ $n = 1 ] && echo -Wl,--defsym=base_t=0,--defsym=base_d=0x100000,--defsym=base_b=0x200000 || echo -Wl,--defsym=base_t=0x100000,--defsym=base_d=0x300000,--defsym=base_b=0x500000) $objs -o "$O/$out.$n.elf"; done; python3 hunk.py "$O/$out.1.elf" "$O/$out.2.elf" "$O/$out"; }
if [ -n "$1" ]; then part "$@"; exit; fi
. ./parts.sh
