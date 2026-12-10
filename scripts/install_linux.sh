#!/usr/bin/env bash
##
# @file install_linux.sh
# @author John Durham
# @date 2026-12-09
# @brief Installs Star Track build dependencies, Hamlib, udev rules, desktop entry, and icons on Ubuntu / OrdnanceOS.
# @details Configures C++20 build tools (CMake, g++, ninja), Python 3 tooling, Hamlib
#          utilities (rotctl/rigctl), dialout group permissions, persistent udev rules
#          for ESP32-S3 and RP2040 USB-CDC controllers, hicolor desktop icons, tray icons,
#          and the Freedesktop startrack.desktop launcher.
##

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"

echo "[StarTrack] Installing Ubuntu / OrdnanceOS dependencies..."

if ! command -v apt-get >/dev/null 2>&1; then
    echo "[StarTrack] ERROR: apt-get not found. This script targets Ubuntu / Debian / OrdnanceOS." >&2
    exit 1
fi

sudo apt-get update
sudo apt-get install -y --no-install-recommends \
    build-essential \
    cmake \
    ninja-build \
    pkg-config \
    git \
    python3 \
    python3-pip \
    python3-venv \
    libhamlib-dev \
    libhamlib-utils \
    openscad

# Add current user to dialout for serial access without root
if id -nG "${USER}" | grep -qw "dialout"; then
    echo "[StarTrack] User '${USER}' is already in the dialout group."
else
    echo "[StarTrack] Adding '${USER}' to dialout group (re-login required to take effect)..."
    sudo usermod -aG dialout "${USER}"
fi

# Install udev rule for deterministic /dev/startrack symlink on ESP32-S3 & RP2040 USB-CDC devices
UDEV_RULE_PATH="/etc/udev/rules.d/99-startrack-rotator.rules"
echo "[StarTrack] Installing udev rule to ${UDEV_RULE_PATH}..."
sudo tee "${UDEV_RULE_PATH}" >/dev/null <<'EOF'
# Star Track Az/El Rotator USB-CDC Controllers (ESP32-S3 & Raspberry Pi Pico RP2040)
SUBSYSTEM=="tty", ATTRS{idVendor}=="303a", ATTRS{idProduct}=="1001", MODE="0660", GROUP="dialout", SYMLINK+="startrack"
SUBSYSTEM=="tty", ATTRS{idVendor}=="2e8a", ATTRS{idProduct}=="000a", MODE="0660", GROUP="dialout", SYMLINK+="startrack"
SUBSYSTEM=="tty", ATTRS{idVendor}=="2e8a", ATTRS{idProduct}=="f00a", MODE="0660", GROUP="dialout", SYMLINK+="startrack"
EOF

sudo udevadm control --reload-rules
sudo udevadm trigger

# Install Linux hicolor icons, tray icons, and Freedesktop .desktop launcher
if [[ ! -d "${REPO_ROOT}/assets/icons/linux/hicolor" && -x "${REPO_ROOT}/scripts/generate_icons.sh" ]]; then
    "${REPO_ROOT}/scripts/generate_icons.sh"
fi

ICON_DEST="${HOME}/.local/share/icons/hicolor"
TRAY_DEST="${HOME}/.local/share/startrack/icons/tray"
APP_DEST="${HOME}/.local/share/applications"

if [[ -d "${REPO_ROOT}/assets/icons/linux/hicolor" ]]; then
    echo "[StarTrack] Installing hicolor icons into ${ICON_DEST}..."
    mkdir -p "${ICON_DEST}" "${TRAY_DEST}" "${APP_DEST}"
    cp -r "${REPO_ROOT}/assets/icons/linux/hicolor/." "${ICON_DEST}/"
    if [[ -d "${REPO_ROOT}/assets/icons/tray" ]]; then
        cp -f "${REPO_ROOT}/assets/icons/tray/"*.png "${TRAY_DEST}/"
    fi
    if [[ -f "${REPO_ROOT}/packaging/linux/startrack.desktop" ]]; then
        cp -f "${REPO_ROOT}/packaging/linux/startrack.desktop" "${APP_DEST}/startrack.desktop"
    fi
    if command -v gtk-update-icon-cache >/dev/null 2>&1; then
        gtk-update-icon-cache -f -t "${ICON_DEST}" || true
    fi
    if command -v update-desktop-database >/dev/null 2>&1; then
        update-desktop-database "${APP_DEST}" || true
    fi
fi

echo "[StarTrack] Linux setup complete. Build with:"
echo "  cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build --parallel && ctest --test-dir build --output-on-failure"
