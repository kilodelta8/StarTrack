#!/usr/bin/env bash
##
# @file generate_icons.sh
# @author John Durham
# @date 2026-12-09
# @brief Converts assets/icon001.* into complete Linux, macOS, tray, and web icon sets.
# @details Generates hicolor PNGs (16..512) and tray icons for Ubuntu Linux / OrdnanceOS,
#          multi-resolution startrack.icns and @2x tray icon for macOS, and favicon.ico
#          (16/32/48), favicon-32x32.png, and apple-touch-icon.png (180x180) for GitHub Pages.
#          Supports ImageMagick (magick/convert), Python Pillow, and native macOS sips+iconutil.
##

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"

SOURCE_ICON=""
for candidate in "${REPO_ROOT}"/assets/icon001.png "${REPO_ROOT}"/assets/icon001.jpg "${REPO_ROOT}"/assets/icon001.jpeg "${REPO_ROOT}"/assets/icon001.webp "${REPO_ROOT}"/assets/icon001.svg; do
    if [[ -f "${candidate}" ]]; then
        SOURCE_ICON="${candidate}"
        break
    fi
done

if [[ -z "${SOURCE_ICON}" ]]; then
    echo "[StarTrack] ERROR: No source icon matching assets/icon001.* found." >&2
    exit 1
fi

OUT_ROOT="${REPO_ROOT}/assets/icons"
LINUX_HICOLOR="${OUT_ROOT}/linux/hicolor"
MACOS_DIR="${OUT_ROOT}/macos"
TRAY_DIR="${OUT_ROOT}/tray"
WEB_DIR="${OUT_ROOT}/web"
TMP_DIR="$(mktemp -d)"
trap 'rm -rf "${TMP_DIR}"' EXIT

mkdir -p "${MACOS_DIR}" "${TRAY_DIR}" "${WEB_DIR}"
for size in 16 24 32 48 64 128 256 512; do
    mkdir -p "${LINUX_HICOLOR}/${size}x${size}/apps"
done

# Detect image resizing backend: ImageMagick -> Pillow -> macOS native sips
BACKEND=""
if command -v magick >/dev/null 2>&1; then
    BACKEND="magick"
elif command -v convert >/dev/null 2>&1; then
    BACKEND="convert"
elif python3 -c "import PIL" >/dev/null 2>&1; then
    BACKEND="pillow"
elif command -v sips >/dev/null 2>&1; then
    BACKEND="sips"
else
    echo "[StarTrack] ERROR: Install ImageMagick (magick/convert) or Python Pillow (pip install pillow)." >&2
    exit 1
fi

echo "[StarTrack] Generating icon sets from ${SOURCE_ICON} using backend '${BACKEND}'..."

# Step 1: Produce a normalized 1024x1024 square PNG master
MASTER_PNG="${TMP_DIR}/master_1024.png"

resize_png() {
    local src="$1"
    local size="$2"
    local dst="$3"
    case "${BACKEND}" in
        magick)
            magick "${src}" -background none -gravity center -resize "${size}x${size}" -extent "${size}x${size}" "PNG32:${dst}"
            ;;
        convert)
            convert "${src}" -background none -gravity center -resize "${size}x${size}" -extent "${size}x${size}" "PNG32:${dst}"
            ;;
        pillow)
            python3 - "${src}" "${size}" "${dst}" <<'PY'
import sys
from PIL import Image

src, size, dst = sys.argv[1], int(sys.argv[2]), sys.argv[3]
im = Image.open(src).convert("RGBA")
side = max(im.width, im.height)
canvas = Image.new("RGBA", (side, side), (0, 0, 0, 255))
canvas.paste(im, ((side - im.width) // 2, (side - im.height) // 2), im)
canvas = canvas.resize((size, size), Image.Resampling.LANCZOS)
canvas.save(dst, format="PNG")
PY
            ;;
        sips)
            # First pad to square using sips if needed, then resample
            local w h side
            w="$(sips -g pixelWidth "${src}" | awk '/pixelWidth/{print $2}')"
            h="$(sips -g pixelHeight "${src}" | awk '/pixelHeight/{print $2}')"
            if [[ "${w}" != "${h}" ]]; then
                side=$(( w > h ? w : h ))
                sips -p "${side}" "${side}" --padColor 000000 -s format png "${src}" --out "${TMP_DIR}/padded.png" >/dev/null
                sips -z "${size}" "${size}" -s format png "${TMP_DIR}/padded.png" --out "${dst}" >/dev/null
            else
                sips -z "${size}" "${size}" -s format png "${src}" --out "${dst}" >/dev/null
            fi
            ;;
    esac
}

resize_png "${SOURCE_ICON}" 1024 "${MASTER_PNG}"

# Step 2: Linux / OrdnanceOS hicolor icons (16..512)
for size in 16 24 32 48 64 128 256 512; do
    resize_png "${MASTER_PNG}" "${size}" "${LINUX_HICOLOR}/${size}x${size}/apps/startrack.png"
done

# Step 3: System tray & macOS menu bar icons
resize_png "${MASTER_PNG}" 22 "${TRAY_DIR}/startrack-tray.png"
resize_png "${MASTER_PNG}" 32 "${TRAY_DIR}/startrack-tray@2x.png"

# Step 4: Web / GitHub Pages icons (favicon-32x32, apple-touch-icon 180x180, multi-res favicon.ico)
resize_png "${MASTER_PNG}" 32 "${WEB_DIR}/favicon-32x32.png"
resize_png "${MASTER_PNG}" 180 "${WEB_DIR}/apple-touch-icon.png"

ICO_16="${LINUX_HICOLOR}/16x16/apps/startrack.png"
ICO_32="${LINUX_HICOLOR}/32x32/apps/startrack.png"
ICO_48="${LINUX_HICOLOR}/48x48/apps/startrack.png"

if [[ "${BACKEND}" == "magick" ]]; then
    magick "${ICO_16}" "${ICO_32}" "${ICO_48}" "${WEB_DIR}/favicon.ico"
elif [[ "${BACKEND}" == "convert" ]]; then
    convert "${ICO_16}" "${ICO_32}" "${ICO_48}" "${WEB_DIR}/favicon.ico"
else
    # Pure Python stdlib PNG-in-ICO packer (works on Linux & macOS with zero external deps)
    python3 - "${WEB_DIR}/favicon.ico" "${ICO_16}" "${ICO_32}" "${ICO_48}" <<'PY'
import pathlib, struct, sys

out_path = pathlib.Path(sys.argv[1])
png_files = [pathlib.Path(p) for p in sys.argv[2:]]
entries = []
for p in png_files:
    raw = p.read_bytes()
    # PNG IHDR width/height live at bytes 16..24 (big-endian uint32)
    w, h = struct.unpack(">II", raw[16:24])
    entries.append((w, h, raw))

header = struct.pack("<HHH", 0, 1, len(entries))
offset = 6 + 16 * len(entries)
dir_bytes = bytearray()
img_bytes = bytearray()
for w, h, raw in entries:
    wb = 0 if w >= 256 else w
    hb = 0 if h >= 256 else h
    dir_bytes += struct.pack("<BBBBHHII", wb, hb, 0, 0, 1, 32, len(raw), offset)
    img_bytes += raw
    offset += len(raw)

out_path.write_bytes(header + dir_bytes + img_bytes)
PY
fi

# Step 5: macOS multi-resolution .icns bundle
ICNS_BUILT=0
if command -v iconutil >/dev/null 2>&1; then
    ICONSET="${TMP_DIR}/startrack.iconset"
    mkdir -p "${ICONSET}"
    resize_png "${MASTER_PNG}" 16   "${ICONSET}/icon_16x16.png"
    resize_png "${MASTER_PNG}" 32   "${ICONSET}/icon_16x16@2x.png"
    resize_png "${MASTER_PNG}" 32   "${ICONSET}/icon_32x32.png"
    resize_png "${MASTER_PNG}" 64   "${ICONSET}/icon_32x32@2x.png"
    resize_png "${MASTER_PNG}" 128  "${ICONSET}/icon_128x128.png"
    resize_png "${MASTER_PNG}" 256  "${ICONSET}/icon_128x128@2x.png"
    resize_png "${MASTER_PNG}" 256  "${ICONSET}/icon_256x256.png"
    resize_png "${MASTER_PNG}" 512  "${ICONSET}/icon_256x256@2x.png"
    resize_png "${MASTER_PNG}" 512  "${ICONSET}/icon_512x512.png"
    cp "${MASTER_PNG}"              "${ICONSET}/icon_512x512@2x.png"
    if iconutil -c icns "${ICONSET}" -o "${MACOS_DIR}/startrack.icns" 2>/dev/null; then
        ICNS_BUILT=1
    fi
fi

if [[ "${ICNS_BUILT}" -eq 0 ]] && python3 -c "import PIL" >/dev/null 2>&1; then
    python3 - "${MASTER_PNG}" "${MACOS_DIR}/startrack.icns" <<'PY'
import sys
from PIL import Image
im = Image.open(sys.argv[1]).convert("RGBA")
im.save(sys.argv[2], format="ICNS", sizes=[(16,16),(32,32),(64,64),(128,128),(256,256),(512,512),(1024,1024)])
PY
    ICNS_BUILT=1
fi

if [[ "${ICNS_BUILT}" -eq 0 ]]; then
    # Pure Python stdlib Apple ICNS container builder (standard PNG OSType chunks, including Retina)
    python3 - "${MACOS_DIR}/startrack.icns" \
        "icp4:${LINUX_HICOLOR}/16x16/apps/startrack.png" \
        "icp5:${LINUX_HICOLOR}/32x32/apps/startrack.png" \
        "ic11:${LINUX_HICOLOR}/32x32/apps/startrack.png" \
        "icp6:${LINUX_HICOLOR}/64x64/apps/startrack.png" \
        "ic12:${LINUX_HICOLOR}/64x64/apps/startrack.png" \
        "ic07:${LINUX_HICOLOR}/128x128/apps/startrack.png" \
        "ic13:${LINUX_HICOLOR}/256x256/apps/startrack.png" \
        "ic08:${LINUX_HICOLOR}/256x256/apps/startrack.png" \
        "ic14:${LINUX_HICOLOR}/512x512/apps/startrack.png" \
        "ic09:${LINUX_HICOLOR}/512x512/apps/startrack.png" \
        "ic10:${MASTER_PNG}" <<'PY'
import pathlib, struct, sys

out_path = pathlib.Path(sys.argv[1])
chunks = bytearray()
for spec in sys.argv[2:]:
    ostype, path = spec.split(":", 1)
    raw = pathlib.Path(path).read_bytes()
    chunks += ostype.encode("ascii") + struct.pack(">I", 8 + len(raw)) + raw

out_path.write_bytes(b"icns" + struct.pack(">I", 8 + len(chunks)) + chunks)
PY
fi

echo "[StarTrack] Icon generation complete:"
echo "  Linux hicolor: ${LINUX_HICOLOR}/<16..512>/apps/startrack.png"
echo "  Tray icons:    ${TRAY_DIR}/startrack-tray.png, startrack-tray@2x.png"
echo "  macOS bundle:  ${MACOS_DIR}/startrack.icns"
echo "  Web icons:     ${WEB_DIR}/favicon.ico, favicon-32x32.png, apple-touch-icon.png"
