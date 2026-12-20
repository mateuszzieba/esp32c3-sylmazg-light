#!/usr/bin/env bash
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/common-test.sh"
check_port
# Always build first, to avoid flashing stale binaries.
bash "$ROOT/scripts/build-test.sh"
check_port
echo "Wgrywanie programu testowego na $PORT..."
"$CLI" upload --fqbn "$FQBN" --port "$PORT" --build-path "$BUILD_DIR" "$SKETCH"
echo "Wgrano. Jesli sekwencja nie ruszyla, nacisnij RESET na plytce."
echo "Monitor: bash scripts/monitor-test.sh $PORT"
