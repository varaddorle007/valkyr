#!/usr/bin/env bash
# Builds build/tapk/Valkyr.apk: the same app, but Tuya's and Voice Monkey's servers are the pretend ones of fakecloud.js. Needs: adb reverse for 8787, 8788 and 8789
cd "$(dirname "$0")/.."; O=build/tapk; rm -rf "$O"; mkdir -p "$O"; cp -r phone "$O/phone"; S="$O/phone/src/app/deckhand"
sed -i 's/HOST = {[^}]*}/HOST = {"127.0.0.1:8787", "127.0.0.1:8788"}/' "$S/Cloud.java"; sed -i 's#MONKEY = "[^"]*"#MONKEY = "http://127.0.0.1:8789"#' "$S/Device.java"; grep -c '127.0.0.1:8788' "$S/Cloud.java"; bash "$O/phone/build.sh"; rm -rf "$O/phone"
