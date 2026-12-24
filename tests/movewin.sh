#!/bin/bash
# While the virtual phone is a real second monitor: what is opened after a touch there has to come to it, and what is opened with the PC's mouse has to stay. bash tests/movewin.sh <x> <y> <w> <h of the phone's monitor>
cd "$(dirname "$0")/.."; . tests/ph.sh; X=$1 Y=$2 W=$3 H=$4 bad=0; E=build/homewin.exe
if [ ! -f $E ] || [ tests/homewin.cpp -nt $E ]; then (get() { grep -m1 "\"$1=" pc/env.bat | sed "s/^set \"$1=//;s/\"\r*$//"; }; VS="$(get VS)"; KIT="$(get KIT)"; V="$(get V)"
export INCLUDE="$VS\\include;$KIT\\Include\\$V\\ucrt;$KIT\\Include\\$V\\um;$KIT\\Include\\$V\\shared" LIB="$VS\\lib\\x64;$KIT\\Lib\\$V\\ucrt\\x64;$KIT\\Lib\\$V\\um\\x64" MSYS_NO_PATHCONV=1 MSYS2_ARG_CONV_EXCL='*'; "$(cygpath -u "$VS")/bin/Hostx64/x64/cl.exe" /nologo /std:c++17 /D_CRT_SECURE_NO_WARNINGS /Fobuild/homewin.obj tests/homewin.cpp /link /OUT:$E >/dev/null) || exit 1; fi
one() { local want=$1 name=$2 o l x y w h; shift 2; [ "$TAP" = 0 ] || t 1250 600 0.15; o="$($E "$@" | tr -d '\r')"; l="$(echo "$o" | tail -1)"; read x y w h _ <<<"$l"; local cx=$((x + w / 2)) cy=$((y + h / 2)) on=0; [ $cx -ge $X ] && [ $cx -lt $((X + W)) ] && [ $cy -ge $Y ] && [ $cy -lt $((Y + H)) ] && [ $w -le $((W + 20)) ] && [ $h -le $((H + 20)) ] && on=1
  if [ $on = $want ]; then echo "  ok   $name: $(echo "$o" | head -1) -> $l"; else echo "  FAIL $name: $(echo "$o" | tr '\n' '|')"; bad=$((bad+1)); fi; }
one 1 "a small window comes to the phone" 200 150 700 450
one 1 "one that puts itself back" 200 150 700 450 back
one 1 "a maximised one stays maximised" 200 150 700 450 max
one 1 "one bigger than the phone's monitor fits" 10 10 1880 1000
one 1 "one that needs a moment to start" 200 150 700 450 late
one 1 "one that stays in the background" 200 150 700 450 quiet
t 1250 600 0.15; $E 0 0 0 0 mouse; TAP=0 one 0 "opened with the mouse on the main screen: stays" 200 150 700 450
one 1 "and after a touch it comes again" 300 200 500 300
sleep 15; TAP=0 one 0 "nobody touched the phone for a while: stays" 200 150 700 450
[ $bad = 0 ] && echo ALL PASSED || echo "$bad FAILED"
