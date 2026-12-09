#!/usr/bin/env bash
# Build the macOS demo (and fetch the TRTC SDK on first run).
#
#   ./scripts/build.sh          # build build/TCloudEffectDemo.app
#   ./scripts/build.sh --run    # build and open it
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
"${ROOT}/scripts/fetch-trtc.sh"

cmake -S "${ROOT}" -B "${ROOT}/build" -DCMAKE_BUILD_TYPE=Release
cmake --build "${ROOT}/build" -j "$(sysctl -n hw.ncpu)"

APP="${ROOT}/build/TCloudEffectDemo.app"
echo "Built ${APP}"

if [ "${1:-}" = "--run" ]; then
    /usr/bin/open "${APP}"
fi
