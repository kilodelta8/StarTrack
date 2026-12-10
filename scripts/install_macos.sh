#!/usr/bin/env bash
##
# @file install_macos.sh
# @author John Durham
# @date 2026-12-09
# @brief Installs Star Track build dependencies, macOS app icon (.icns), and menu bar tray icons.
# @details Verifies Xcode Command Line Tools and Homebrew on Apple Silicon and Intel macOS,
#          installs CMake, Ninja, Hamlib, and Python 3, and stages startrack.icns plus retina
#          menu bar tray icons under ~/Library/Application Support/StarTrack/icons/.
##

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"

echo "[StarTrack] Checking macOS toolchain..."

if ! xcode-select -p >/dev/null 2>&1; then
    echo "[StarTrack] Xcode Command Line Tools not found. Launching installer..."
    xcode-select --install
    echo "[StarTrack] Re-run this script after Xcode Command Line Tools installation completes."
    exit 1
fi

if ! command -v brew >/dev/null 2>&1; then
    echo "[StarTrack] ERROR: Homebrew is required. Install from https://brew.sh and re-run." >&2
    exit 1
fi

echo "[StarTrack] Installing build and ham radio dependencies via Homebrew..."
brew update
brew install cmake ninja pkg-config hamlib python@3

# Generate and stage macOS .icns app icon and menu bar tray icons
if [[ ! -f "${REPO_ROOT}/assets/icons/macos/startrack.icns" && -x "${REPO_ROOT}/scripts/generate_icons.sh" ]]; then
    "${REPO_ROOT}/scripts/generate_icons.sh"
fi

MACOS_SUPPORT_ICONS="${HOME}/Library/Application Support/StarTrack/icons"
if [[ -f "${REPO_ROOT}/assets/icons/macos/startrack.icns" ]]; then
    echo "[StarTrack] Staging macOS .icns and tray icons into ${MACOS_SUPPORT_ICONS}..."
    mkdir -p "${MACOS_SUPPORT_ICONS}/macos" "${MACOS_SUPPORT_ICONS}/tray"
    cp -f "${REPO_ROOT}/assets/icons/macos/startrack.icns" "${MACOS_SUPPORT_ICONS}/macos/startrack.icns"
    if [[ -d "${REPO_ROOT}/assets/icons/tray" ]]; then
        cp -f "${REPO_ROOT}/assets/icons/tray/"*.png "${MACOS_SUPPORT_ICONS}/tray/"
    fi
fi

echo "[StarTrack] Optional CAD previewer: install OpenSCAD via 'brew install --cask openscad'."
echo "[StarTrack] Note: USB-CDC rotator devices appear under /dev/cu.usbmodem* or /dev/cu.usbserial*."
echo "[StarTrack] macOS setup complete. Build Universal2 with:"
echo '  cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" -DCMAKE_OSX_DEPLOYMENT_TARGET="12.0"'
echo "  cmake --build build --parallel && ctest --test-dir build --output-on-failure"
