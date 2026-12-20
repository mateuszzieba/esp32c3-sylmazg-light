#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
DIR="$(mktemp -d)"
trap 'rm -rf "$DIR"' EXIT
g++ -std=c++11 -O2 -Wall -Wextra -Werror "$ROOT/tests/test_lighting.cpp" -o "$DIR/lighting"
g++ -std=c++11 -O2 -Wall -Wextra -Werror "$ROOT/tests/test_network.cpp" -o "$DIR/network"
"$DIR/lighting"
"$DIR/network"
g++ -std=c++11 -O2 -Wall -Wextra -Werror "$ROOT/tests/test_pwm.cpp" -o "$DIR/pwm"
"$DIR/pwm"
