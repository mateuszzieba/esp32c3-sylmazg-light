#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd -P)"
cd "$ROOT"
PORT="${1:-/dev/ttyACM0}"
PUBLISH="${2:-}"
if [[ -n "$PUBLISH" && "$PUBLISH" != --publish ]]; then echo "Uzycie: $0 [port] [--publish]";exit 1;fi
[[ -c "$PORT" ]] || { echo "Brak ESP32 na $PORT";exit 1; }
if command -v fuser >/dev/null && fuser -s "$PORT"; then echo "Zamknij monitor USB (Ctrl+C).";exit 1;fi
if [[ "$PUBLISH" == --publish ]];then
  [[ "$(git rev-parse --show-toplevel)" == "$ROOT" && "$(git branch --show-current)" == main ]] || { echo "Wymagane repo projektu na main.";exit 1; }
  case "$(git remote get-url origin)" in
    https://github.com/mateuszzieba/esp32c3-sylmazg-light|https://github.com/mateuszzieba/esp32c3-sylmazg-light.git|git@github.com:mateuszzieba/esp32c3-sylmazg-light|git@github.com:mateuszzieba/esp32c3-sylmazg-light.git) ;;
    *) echo "Nieoczekiwany origin. Przerwano.";exit 1;;
  esac
  git diff --cached --quiet || { echo "Najpierw uporzadkuj staging Git.";exit 1; }
fi
bash scripts/test-logic.sh
if [[ -r "$PORT" && -w "$PORT" ]];then
  bash scripts/flash-firmware.sh "$PORT"
else
  sudo -u "$USER" -g dialout bash scripts/flash-firmware.sh "$PORT"
fi
if [[ "$PUBLISH" == --publish ]];then
  git add -- firmware/firmware.ino firmware/output_pwm.h tests/test_pwm.cpp scripts/test-logic.sh scripts/update-v221.sh scripts/public-files.txt README.md
  if ! git diff --cached --quiet;then git commit -m "Firmware v2.2.1: hardware PWM with non-overlapping polarity slots";fi
  git push origin main
fi
echo "Firmware v2.2.1 wgrany. APK v2.2 pozostaje bez zmian."
echo "Monitor: info powinien pokazac PWM sprzetowy LEDC: 2000 Hz."
