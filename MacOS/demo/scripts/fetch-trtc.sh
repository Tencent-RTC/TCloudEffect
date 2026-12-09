#!/usr/bin/env bash
# Fetch the macOS TRTC SDK (XCFramework) used by this demo.
#
#   ./scripts/fetch-trtc.sh
#
# The archive is a vendor SDK from Tencent Cloud. It is not committed (78 MB); this
# script downloads the pinned release and extracts it under sdk/trtc/.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
DEST="${ROOT}/sdk/trtc"
VERSION="13.6.21648"
URL="https://liteav.sdk.qcloud.com/download/releases/13.6/TXLiteAVSDK_TRTC_Mac_${VERSION}_SDK_en.tar.bz2"

if [ -d "${DEST}/TXLiteAVSDK_TRTC_Mac/TXLiteAVSDK_TRTC_Mac.xcframework" ]; then
    echo "TRTC macOS SDK already present: ${DEST}"
    exit 0
fi

echo "Downloading TXLiteAVSDK_TRTC_Mac ${VERSION} ..."
mkdir -p "${DEST}"
TMP="$(mktemp -d)"
trap 'rm -rf "${TMP}"' EXIT
curl -fL --retry 3 --connect-timeout 15 -o "${TMP}/trtc.tar.bz2" "${URL}"
tar -xjf "${TMP}/trtc.tar.bz2" -C "${DEST}"
echo "Installed to ${DEST}"
