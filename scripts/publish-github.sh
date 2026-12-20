#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
REPO_NAME="esp32c3-sylmazg-light"
command -v git >/dev/null || { echo "Zainstaluj git";exit 1; }
command -v gh >/dev/null || { echo "Zainstaluj gh: sudo apt install gh";exit 1; }
gh auth status --hostname github.com >/dev/null 2>&1 || { echo "Zaloguj sie: gh auth login --hostname github.com --web --git-protocol https";exit 1; }
OWNER="$(gh api user --jq .login)"
ACCOUNT_ID="$(gh api user --jq .id)"
if gh repo view "$OWNER/$REPO_NAME" --json url,visibility >/dev/null 2>&1;then
  echo "Repozytorium o tej nazwie juz istnieje. Nie zmieniam jego widocznosci ani zawartosci."
  gh repo view "$OWNER/$REPO_NAME" --json url,visibility;exit 1
fi
if [[ -e .git ]];then
  echo "Ten katalog ma juz historie Git. Aby nie opublikowac przypadkowych danych, uzyj swiezej kopii paczki v2.";exit 1
fi
# Explicitly stage only the release manifest, never local credentials or build output.
mapfile -t FILES < scripts/public-files.txt
for f in "${FILES[@]}";do [[ -f "$f" ]]||{ echo "Brakuje pliku: $f";exit 1; };done
echo "Zostanie utworzone PUBLICZNE repo: https://github.com/$OWNER/$REPO_NAME"
echo "Obejmuje wylacznie pliki z scripts/public-files.txt. Sprawdz je, jesli modyfikowales kod."
read -r -p "Wpisz PUBLIC aby opublikowac: " ANSWER
[[ "$ANSWER" == PUBLIC ]]||{ echo "Anulowano";exit 1; }
git init -b main
git config --local user.name "$OWNER"
git config --local user.email "$ACCOUNT_ID+$OWNER@users.noreply.github.com"
git add -- "${FILES[@]}"
git diff --cached --stat
git commit -m "Sylmazg Light v2: ESP32 firmware, Android controller and hardware"
gh repo create "$OWNER/$REPO_NAME" --public --description "ESP32-C3 + DRV8833 DIY LED controller with Wi-Fi and Bluetooth LE" --source . --remote origin --push
gh repo view "$OWNER/$REPO_NAME" --json url,visibility
