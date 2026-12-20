#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
SDK=""
for d in "${ANDROID_SDK_ROOT:-}" "${ANDROID_HOME:-}" "$HOME/Android/Sdk" "$HOME/android-sdk" /usr/lib/android-sdk /opt/android-sdk; do
  if [[ -d "$d/platforms" && -d "$d/build-tools" ]];then SDK="$d";break;fi
done
if [[ -z "$SDK" ]];then echo "Nie znaleziono Android SDK. Ustaw ANDROID_HOME lub zainstaluj SDK (platforma 34 i build-tools).";exit 1;fi
PLATFORM="$(find "$SDK/platforms" -name android.jar | sort -V | tail -1)"
BT="$(find "$SDK/build-tools" -type f -name aapt2 | sort -V | tail -1)"
[[ -n "$PLATFORM" && -n "$BT" ]] || { echo "Brakuje android.jar lub aapt2 w Android SDK";exit 1; }
VERSION="$(basename "$(dirname "$PLATFORM")")"
if [[ ! "$VERSION" =~ ^android-[0-9]+$ ]] || (( ${VERSION#android-} < 34 ));then echo "Potrzebna platforma Android SDK 34 lub nowsza";exit 1;fi
BT="$(dirname "$BT")"
for f in aapt2 d8 zipalign apksigner;do [[ -x "$BT/$f" ]]||{ echo "Brakuje $BT/$f";exit 1;};done
command -v javac >/dev/null || { echo "Brakuje JDK: sudo apt install default-jdk";exit 1; }
rm -rf build/classes build/dex
mkdir -p build/classes build/dex
rm -f build/dex/*.dex build/unsigned.apk build/aligned.apk
"$BT/aapt2" link -I "$PLATFORM" --manifest AndroidManifest.xml -A assets -o build/unsigned.apk
javac -encoding UTF-8 --release 8 -classpath "$PLATFORM" -d build/classes $(find src -name '*.java')
mapfile -t CLASSES < <(find build/classes -name '*.class')
"$BT/d8" --min-api 23 --lib "$PLATFORM" --output build/dex "${CLASSES[@]}"
python3 - <<'PY'
import zipfile,pathlib
with zipfile.ZipFile('build/unsigned.apk','a',zipfile.ZIP_DEFLATED) as z:
    for p in pathlib.Path('build/dex').glob('*.dex'):z.write(p,p.name)
PY
"$BT/zipalign" -f 4 build/unsigned.apk build/aligned.apk
KEY="$HOME/.android/sylmazg-light-debug.keystore"
mkdir -p "$(dirname "$KEY")"
if [[ ! -f "$KEY" ]];then keytool -genkeypair -keystore "$KEY" -storepass android -keypass android -alias sylmazg -keyalg RSA -keysize 2048 -validity 10000 -dname "CN=Sylmazg Light,O=DIY,C=PL";fi
"$BT/apksigner" sign --ks "$KEY" --ks-key-alias sylmazg --ks-pass pass:android --key-pass pass:android --out SylmazgLight-v2.2.apk build/aligned.apk
"$BT/apksigner" verify SylmazgLight-v2.2.apk
echo "Gotowe: $(realpath SylmazgLight-v2.2.apk)"
