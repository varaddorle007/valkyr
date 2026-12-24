#!/bin/bash
# Real pictures a second at 30, 60, 90 and 120. bash tests/rates.sh [seconds] [rates]
cd "$(dirname "$0")/.." || exit 1; get() { grep -m1 "\"$1=" pc/env.bat | sed "s/^set \"$1=//;s/\"\r*$//"; }; VS="$(get VS)"; KIT="$(get KIT)"; V="$(get V)"
if [ ! -f build/bar.exe ] || [ tests/bar.cpp -nt build/bar.exe ]; then INCLUDE="$VS\\include;$KIT\\Include\\$V\\ucrt;$KIT\\Include\\$V\\um;$KIT\\Include\\$V\\shared" LIB="$VS\\lib\\x64;$KIT\\Lib\\$V\\ucrt\\x64;$KIT\\Lib\\$V\\um\\x64" MSYS_NO_PATHCONV=1 "$(cygpath -u "$VS")/bin/Hostx64/x64/cl" /nologo /EHsc /O1 /MT /Fobuild/ tests/bar.cpp /link /OUT:build/bar.exe | grep -v "^bar.cpp" ; fi
node tests/rates.js "$@"
