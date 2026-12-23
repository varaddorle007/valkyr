#!/usr/bin/env bash
# Builds Deckhand.apk with the Android tools that are already on this PC. No Gradle, nothing is downloaded.
set -e; cd "$(dirname "$0")"; SDK="$LOCALAPPDATA/Android/Sdk"; BT="$SDK/build-tools/36.1.0"; JAR="$SDK/platforms/android-35/android.jar"; J="/c/Program Files/Android/Android Studio/jbr/bin"; O=../build/apk; rm -rf "$O"; mkdir -p "$O/cls" "$O/dex"
"$BT/aapt2" compile --dir res -o "$O/res.zip"; "$BT/aapt2" link -I "$JAR" --manifest AndroidManifest.xml -A assets -o "$O/base.apk" "$O/res.zip" --min-sdk-version 26 --target-sdk-version 35 -0 ttf
"$J/javac" -encoding UTF-8 -nowarn -Xlint:-options -Xlint:-deprecation -XDstringConcat=inline -source 11 -target 11 -cp "$JAR" -d "$O/cls" src/app/deckhand/*.java 2>&1 | grep -v "^Note:" || true
ls "$O/cls/app/deckhand/Main.class" >/dev/null
"$J/java" -cp "$BT/lib/d8.jar" com.android.tools.r8.D8 --release --min-api 26 --lib "$JAR" --output "$O/dex" "$O"/cls/app/deckhand/*.class
cp "$O/base.apk" "$O/u.apk"; (cd "$O/dex" && "$J/jar" uf ../u.apk classes.dex); "$BT/zipalign" -f -p 4 "$O/u.apk" "$O/a.apk"
# The signing key stays in this folder. Keep it: updates must be signed with the same key.
if [ ! -f deckhand.keystore ]; then P=$(node -e 'console.log(require("crypto").randomBytes(18).toString("hex"))'); echo "$P" > keystore-password.txt; "$J/keytool" -genkeypair -keystore deckhand.keystore -storepass "$P" -keypass "$P" -alias deckhand -keyalg RSA -keysize 2048 -validity 10950 -dname "CN=Deckhand" >/dev/null 2>&1; fi
P=$(cat keystore-password.txt); "$J/java" -jar "$BT/lib/apksigner.jar" sign --ks deckhand.keystore --ks-pass "pass:$P" --ks-key-alias deckhand --out ../Deckhand.apk "$O/a.apk"; rm -f ../Deckhand.apk.idsig; "$J/java" -jar "$BT/lib/apksigner.jar" verify --print-certs ../Deckhand.apk | head -1; ls -la ../Deckhand.apk
