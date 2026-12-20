#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd -P)"
cd "$ROOT"
PORT="${1:-/dev/ttyACM0}"
REPO="mateuszzieba/esp32c3-sylmazg-light"
TAG="v2.2"
APK="android/SylmazgLight-v2.2.apk"

echo "=== Sylmazg Light v2.2 | $ROOT ==="
for cmd in git gh; do command -v "$cmd" >/dev/null || { echo "Brakuje $cmd"; exit 1; }; done
[[ "$(git rev-parse --show-toplevel)" == "$ROOT" ]] || { echo "Wejdz do aktualnego repozytorium projektu, nie do backupu."; exit 1; }
[[ "$(git branch --show-current)" == main ]] || { echo "Przed aktualizacja przelacz repozytorium na main."; exit 1; }
ORIGIN="$(git remote get-url origin)"
case "$ORIGIN" in
  "https://github.com/$REPO"| "https://github.com/$REPO.git"| "git@github.com:$REPO"| "git@github.com:$REPO.git"| "ssh://git@github.com/$REPO.git") ;;
  *) echo "Origin nie jest oczekiwanym repozytorium $REPO. Przerwano."; exit 1 ;;
esac
gh auth status --hostname github.com >/dev/null 2>&1 || { echo "Zaloguj sie: gh auth login"; exit 1; }
[[ "$(gh repo view "$REPO" --json visibility --jq .visibility)" == PUBLIC ]] || { echo "Repozytorium nie jest publiczne. Przerwano."; exit 1; }
git diff --cached --quiet || { echo "Sa juz pliki w stagingu Git. Commituj je lub wycofaj staging przed uruchomieniem aktualizacji."; exit 1; }
[[ -c "$PORT" ]] || { echo "Brak ESP32 na $PORT";exit 1; }
if command -v fuser >/dev/null && fuser -s "$PORT"; then echo "Zamknij monitor portu USB (Ctrl+C) i ponow."; exit 1; fi

echo "=== 1/4 Testy logiki i budowa APK ==="
bash scripts/test-logic.sh
bash android/build-ubuntu.sh
[[ -s "$APK" ]] || { echo "Nie powstal APK.";exit 1; }

echo "=== 2/4 Kompilacja i wgranie firmware ==="
if [[ -r "$PORT" && -w "$PORT" ]];then
    bash scripts/flash-firmware.sh "$PORT"
else
    sudo -u "$USER" -g dialout bash scripts/flash-firmware.sh "$PORT"
fi

echo "=== 3/4 Aktualizacja zrodel GitHub ==="
git add -- firmware/firmware.ino firmware/web_ui.h firmware/network_policy.h tests/test_network.cpp \
  android/AndroidManifest.xml android/assets/index.html android/build-ubuntu.sh \
  android/src/pl/sylmazg/light/MainActivity.java README.md \
  scripts/update-v22.sh scripts/public-files.txt
if ! git diff --cached --quiet;then
  git commit -m "Sylmazg Light v2.2: SuperMini Wi-Fi power fix, per-router IP settings and address suggestions"
fi
git push origin main

echo "=== 4/4 Publikacja APK v2.2 ==="
HEAD_SHA="$(git rev-parse HEAD)"
if gh release view "$TAG" --repo "$REPO" >/dev/null 2>&1;then
  git fetch origin "refs/tags/$TAG:refs/tags/$TAG"
  [[ "$(git rev-parse "$TAG^{commit}")" == "$HEAD_SHA" ]] || { echo "Wydanie $TAG juz dotyczy innego commita. Nie nadpisuje go.";exit 1; }
  gh release upload "$TAG" "$APK" --repo "$REPO" --clobber
else
  gh release create "$TAG" "$APK" --repo "$REPO" --target "$HEAD_SHA" \
    --title "Sylmazg Light v2.2" \
    --notes "Moc Wi-Fi 8.5 dBm, proponowane adresy, opcjonalne statyczne IP osobno dla obu routerow. Sterowanie Wi-Fi i BLE."
fi
echo "=== GOTOWE ==="
echo "Pobierz APK: https://github.com/$REPO/releases/download/$TAG/SylmazgLight-v2.2.apk"
echo "ESP32 ma nowy firmware. Kod lokalny: zachowany z poprzedniej wersji (domyslnie 12345678)."
echo "Po restarcie i podlaczeniu do zasilacza aplikacja powinna odnalezc sterownik w tej samej sieci LAN."
echo "Monitor: sudo -u \"\$USER\" -g dialout bash scripts/monitor-firmware.sh $PORT"
