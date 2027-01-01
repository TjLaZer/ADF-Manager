#!/bin/bash
# Puts what build.sh made into an LHA archive: package.sh OUT.lha. Needs jlha (package jlha-utils).
set -e; cd "$(dirname "$0")"; O="${O:-/tmp/adfm_amiga}"; W=$(mktemp -d); D="$W/ADFManager"; mkdir -p "$D/Parts"
cp "$O/lite/ADFManager" "$O/icon/IconMaker" "$D/"; cp "$O"/{Unpack,UnpackMore,Archives,Code} "$D/Parts/"; cp README "$D/README"; iconv -f UTF-8 -t ISO-8859-1//TRANSLIT ../LICENSES.txt | tr -d '\r' > "$D/LICENSES"; cp icons/{ADFManager,IconMaker,README}.info "$D/"; cp icons/README.info "$D/LICENSES.info"; cp icons/drawer.info "$W/ADFManager.info"
(cd "$W"; jlha aq2 t.lzh ADFManager.info ADFManager >/dev/null 2>&1); python3 lha0.py "$W/t.lzh" "$1"; rm -rf "$W"
