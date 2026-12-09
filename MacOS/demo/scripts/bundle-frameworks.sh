#!/usr/bin/env bash
# Copy the TRTC frameworks into the app bundle and ad-hoc sign them.
#
#   bundle-frameworks.sh <Contents-dir> <TXLiteAVSDK_TRTC_Mac-root>
set -euo pipefail

CONTENT="$1"
TRTC_ROOT="$2"
FRAMEWORKS="${CONTENT}/Frameworks"

mkdir -p "${FRAMEWORKS}"

# Some TRTC copies keep only Versions/A (the usual top-level Headers / binary symlinks
# were dropped when the SDK was copied). Restore the standard layout, otherwise dyld
# cannot find `<Name>.framework/<Name>` at launch.
normalize_framework() {
    fw="$1"
    name="$(basename "${fw}" .framework)"
    [ -d "${fw}/Versions/A" ] || return 0
    [ -e "${fw}/Versions/Current" ] || ln -s "A" "${fw}/Versions/Current"
    [ -e "${fw}/${name}" ] || ln -s "Versions/Current/${name}" "${fw}/${name}"
    for sub in Headers Modules Resources; do
        if [ -d "${fw}/Versions/A/${sub}" ] && [ ! -e "${fw}/${sub}" ]; then
            ln -s "Versions/Current/${sub}" "${fw}/${sub}"
        fi
    done
}

for name in TXLiteAVSDK_TRTC_Mac TXFFmpeg TXSoundTouch; do
    src="${TRTC_ROOT}/${name}.xcframework/macos-arm64_x86_64/${name}.framework"
    dst="${FRAMEWORKS}/${name}.framework"
    if [ ! -d "${dst}" ]; then
        /usr/bin/ditto "${src}" "${dst}"
    fi
    normalize_framework "${dst}"
    # Ad-hoc signing is enough for local camera/microphone prompts.
    /usr/bin/codesign --force --sign - "${dst}" >/dev/null 2>&1 || true
done

# Adding frameworks invalidates the app signature; re-sign the bundle last.
/usr/bin/codesign --force --sign - "${CONTENT}/.." >/dev/null 2>&1 || true
