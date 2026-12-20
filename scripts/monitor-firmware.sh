#!/usr/bin/env bash
set -euo pipefail
source "$(dirname "$0")/common-firmware.sh"
check_port
"$CLI" monitor --port "$PORT" --config baudrate=115200
