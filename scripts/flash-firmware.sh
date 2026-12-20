#!/usr/bin/env bash
set -euo pipefail
source "$(dirname "$0")/common-firmware.sh"
check_port
bash "$ROOT/scripts/build-firmware.sh"
check_port
"$CLI" upload --fqbn "$FQBN" --port "$PORT" --build-path "$BUILD_DIR" "$SKETCH"
echo "Wgrano. Nacisnij RESET, potem uruchom monitor-firmware.sh."
