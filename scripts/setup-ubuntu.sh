#!/usr/bin/env bash
set -euo pipefail
export PATH="$HOME/.local/bin:$PATH"
command -v arduino-cli >/dev/null || { echo "Arduino CLI nie jest w PATH. Uzyj instalatora Arduino CLI.";exit 1; }
URL=https://espressif.github.io/arduino-esp32/package_esp32_index.json
if ! arduino-cli core list | awk '$1=="esp32:esp32" && $2=="3.3.5"{ok=1} END{exit !ok}'; then
  arduino-cli core update-index --additional-urls "$URL"
  arduino-cli core install esp32:esp32@3.3.5 --additional-urls "$URL"
fi
arduino-cli core list
echo "ESP32 core 3.3.5 gotowy. Projekt nie wymaga dodatkowej biblioteki BLE."
