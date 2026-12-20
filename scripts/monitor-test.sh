#!/usr/bin/env bash
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/common-test.sh"
check_port
echo "USB: $PORT | 0=OFF, 1=A, 2=B, 3=slow, 4=both, a=auto, ?=help"
echo "Wpisz komende i nacisnij Enter. Ctrl+C zamyka monitor."
exec "$CLI" monitor --port "$PORT" --config baudrate=115200
