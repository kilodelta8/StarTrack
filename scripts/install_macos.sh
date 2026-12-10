#!/usr/bin/env bash
##
# @file install_macos.sh
# @author John Steven Durham (KD8UFZ)
# @date 2026-12-09
# @brief Installs Star Track build dependencies and optional Hamlib/OpenSCAD tooling on macOS.
# @details Verifies Xcode Command Line Tools and Homebrew on Apple Silicon and Intel macOS,
#          then installs CMake, Ninja, Hamlib, and Python 3 needed to compile and test Star Track.
##

set -euo pipefail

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

echo "[StarTrack] Optional CAD previewer: install OpenSCAD via 'brew install --cask openscad'."
echo "[StarTrack] Note: USB-CDC rotator devices appear under /dev/cu.usbmodem* or /dev/cu.usbserial*."
echo "[StarTrack] macOS setup complete. Build with:"
echo "  cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --parallel && ctest --test-dir build --output-on-failure"
