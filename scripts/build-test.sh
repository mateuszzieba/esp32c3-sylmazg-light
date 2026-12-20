#!/usr/bin/env bash
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/common-test.sh"
mkdir -p "$BUILD_DIR"
echo "Kompilacja programu testowego ESP32-C3..."
"$CLI" compile --fqbn "$FQBN" --build-path "$BUILD_DIR" "$SKETCH"
echo "Kompilacja zakonczona: $BUILD_DIR"
