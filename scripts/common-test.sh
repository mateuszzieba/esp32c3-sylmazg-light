#!/usr/bin/env bash
# This file is sourced from the other scripts.
ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
if command -v arduino-cli >/dev/null 2>&1; then
  CLI="$(command -v arduino-cli)"
elif [[ -x "$HOME/.local/bin/arduino-cli" ]]; then
  CLI="$HOME/.local/bin/arduino-cli"
else
  echo "Brak arduino-cli. Zainstaluj Arduino CLI zgodnie z README." >&2
  exit 1
fi
FQBN="esp32:esp32:esp32c3:CDCOnBoot=cdc,UploadSpeed=115200"
SKETCH="$ROOT/hardware_test"
BUILD_DIR="$ROOT/.build/hardware_test"
PORT="${1:-/dev/ttyACM0}"
check_port() {
  if [[ ! -c "$PORT" ]]; then
    echo "Nie znaleziono portu: $PORT. Dostepne porty:" >&2
    "$CLI" board list || true
    exit 1
  fi
  if [[ ! -r "$PORT" || ! -w "$PORT" ]]; then
    echo "Brak dostepu do $PORT. Wykonaj:" >&2
    echo 'sudo usermod -aG dialout "$USER"' >&2
    echo 'newgrp dialout' >&2
    exit 1
  fi
}
