#!/usr/bin/env bash
ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
export PATH="$HOME/.local/bin:$PATH"
if command -v arduino-cli >/dev/null 2>&1;then CLI="$(command -v arduino-cli)"
else echo "Nie znaleziono arduino-cli";exit 1;fi
FQBN="${FQBN:-esp32:esp32:esp32c3:CDCOnBoot=cdc,UploadSpeed=115200,PartitionScheme=huge_app}"
SKETCH="$ROOT/firmware"
BUILD_DIR="$ROOT/.build/firmware"
PORT="${1:-/dev/ttyACM0}"
check_core(){
 if ! "$CLI" core list | awk '$1=="esp32:esp32" && $2=="3.3.5"{ok=1} END{exit !ok}';then echo "Wymagany esp32:esp32 3.3.5. Uruchom bash scripts/setup-ubuntu.sh";exit 1;fi
}
check_port(){
 if [[ ! -c "$PORT" || ! -r "$PORT" || ! -w "$PORT" ]];then
  echo "Brak dostepu do $PORT. Uzyj sudo -u \"\$USER\" -g dialout bash scripts/flash-firmware.sh $PORT";"$CLI" board list;exit 1
 fi
}
