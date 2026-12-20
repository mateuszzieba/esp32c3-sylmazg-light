#!/usr/bin/env bash
set -euo pipefail
source "$(dirname "$0")/common-firmware.sh"
check_core
mkdir -p "$BUILD_DIR"
# Always synchronize the embedded page with the Android asset.
python3 "$ROOT/scripts/embed-web.py"
"$CLI" compile --fqbn "$FQBN" --build-path "$BUILD_DIR" "$SKETCH"
