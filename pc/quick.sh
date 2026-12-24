#!/bin/bash
# Builds the test version (build/pct/Valkyr.exe) and compiles only what changed. bash pc/quick.sh
cd "$(dirname "$0")/src" || exit 1; O=../../build/pct; mkdir -p $O
get() { grep -m1 "\"$1=" ../env.bat | sed "s/^set \"$1=//;s/\"\r*$//"; }
VS="$(get VS)"; KIT="$(get KIT)"; V="$(get V)"
export INCLUDE="$VS\\include;$KIT\\Include\\$V\\ucrt;$KIT\\Include\\$V\\um;$KIT\\Include\\$V\\shared;$KIT\\Include\\$V\\winrt;$KIT\\Include\\$V\\cppwinrt" LIB="$VS\\lib\\x64;$KIT\\Lib\\$V\\ucrt\\x64;$KIT\\Lib\\$V\\um\\x64"
export PATH="$(cygpath -u "$VS")/bin/Hostx64/x64:$(cygpath -u "$KIT")/bin/$V/x64:$PATH" MSYS_NO_PATHCONV=1 MSYS2_ARG_CONV_EXCL='*'
L=(); for f in $(grep -o '[a-z]*\.cpp' ../build.bat | sort -u); do case $f in dhlight.cpp|dhscreen.cpp) continue;; esac; o=$O/q-${f%.cpp}.obj; if [ ! -f $o ] || [ $f -nt $o ] || [ dh.h -nt $o ] || { [ others.h -nt $o ] && grep -q others.h $f; } || { [ ui.h -nt $o ] && grep -q ui.h $f; }; then L+=($f); rm -f $o; fi; done
for h in dhlight dhscreen; do if [ ! -f $O/$h.exe ] || [ $h.cpp -nt $O/$h.exe ] || [ vdd.h -nt $O/$h.exe ]; then cl /nologo /std:c++17 /EHsc /O1 /MT /W3 /utf-8 /Fo$O/ $h.cpp /link /SUBSYSTEM:WINDOWS /OUT:$O/$h.exe || exit 1; fi; done
[ $O/app.res -nt app.rc ] && [ $O/app.res -nt app.ico ] && [ $O/app.res -nt icons.txt ] && [ $O/app.res -nt $O/dhlight.exe ] && [ $O/app.res -nt $O/dhscreen.exe ] || rc /nologo /i $O /fo $O/app.res app.rc || exit 1
i=0; for f in "${L[@]}"; do nice cl /nologo /c /std:c++17 /EHsc /O1 /Gy /MT /W3 /utf-8 /DDH_TEST /D_CRT_SECURE_NO_WARNINGS /Fo$O/q-${f%.cpp}.obj $f > $O/q-${f%.cpp}.log 2>&1 & i=$((i+1)); [ $((i % 4)) = 0 ] && wait; done; wait
cat $O/q-*.log 2>/dev/null | grep -E "error|warning" ; rm -f $O/q-*.log; for f in "${L[@]}"; do [ -f $O/q-${f%.cpp}.obj ] || { echo "FAILED $f"; exit 1; }; done
nice link /nologo /OPT:REF /OPT:ICF /SUBSYSTEM:WINDOWS /DELAYLOAD:d3d11.dll /DELAYLOAD:dxgi.dll /DELAYLOAD:mfplat.dll /DELAYLOAD:gdiplus.dll /DELAYLOAD:dwmapi.dll /DELAYLOAD:newdev.dll delayimp.lib $O/q-*.obj $O/app.res /OUT:$O/Valkyr.exe | grep -v "Creating library" ; [ ${PIPESTATUS[0]} = 0 ] && echo "Built (${#L[@]} files)"
