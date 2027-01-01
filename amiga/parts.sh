E1="../src/adf.cpp ../src/formats.cpp ../src/basic.cpp ../src/imploder.cpp"; T="$(find ../src/third/ancient -name '*.cpp')"; H="$(find ../src/third/lhasa -name '*.c' | grep -v -e lh_new_decoder.c -e tree_decode.c -e pma_common.c -e bit_stream_reader.c -e lha_arch_win32.c)"; C="$(find ../src/third/capstone -name '*.c')"
mkdir -p "$O/lite"; O0="$O"; F0="$F"; export O="$O0/lite" F="$F0 -DLITE"; part ADFManager crt.s rt.cpp gui.cpp disk.cpp main.cpp view.cpp floppy.cpp $E1 ../src/picture.cpp ../src/crunch.cpp ../src/icon.cpp
A=../src/third/ancient/src; B="$A/API.cpp $A/Decompressor.cpp $A/InputStream.cpp $A/OutputStream.cpp $A/XPKDecompressor.cpp $(ls $A/common/*.cpp)"
set_() { local F0="$F0"; [ $1 = 3 ] || F0="${F0/-Os/-O2}"; mkdir -p "$O0/set$1"; export O="$O0/set$1" F="$F0 -DANCIENT_SET=$1"; S=$1; N=$2; shift 2; part $N crt.s rt.cpp part_unpack.cpp $E1 "$@"; mv "$O/$N" "$O0/"; }
set_ 1 Unpack $B $A/{CRM,GRND,Ice,IMP,JAMPacker,PP,RNC,TPWM,StoneCracker,ByteKiller}Decompressor.cpp $A/DLTADecode.cpp $(ls $A/LZWDecoder.cpp)
set_ 2 Archives $B $A/DMSDecompressor.cpp $H ../mac/lha_arch_unix.c
set_ 3 UnpackMore $T; export O="$O0" F="$F0"
part Code crt.s rt.cpp part_code.cpp $E1 $C
mkdir -p "$O0/icon"; export O="$O0/lite" F="$F0 -DLITE"; part IconMaker crt.s rt.cpp gui.cpp disk.cpp iconwin.cpp view.cpp $E1 ../src/picture.cpp ../src/icon.cpp ../src/crunch.cpp; mv "$O0/lite/IconMaker" "$O0/icon/"
