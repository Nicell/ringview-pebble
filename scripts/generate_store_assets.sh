#!/bin/sh
set -eu

ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
SOURCE="$ROOT/store-assets/source"
OUTPUT="$ROOT/store-assets"
MENU_ICON="$ROOT/resources/menu-icon.png"
TEMP_DIR=$(mktemp -d "${TMPDIR:-/tmp}/ringview-store-assets.XXXXXX")
TEMP_BANNER="$TEMP_DIR/banner.png"
TEMP_SVG="$TEMP_DIR/banner.svg"
GABBRO_FRAME="$SOURCE/repebble-gabbro.png"
EMERY_FRAME="$SOURCE/repebble-emery.png"
trap 'rm -rf "$TEMP_DIR"' EXIT

command -v rsvg-convert >/dev/null
command -v magick >/dev/null
command -v curl >/dev/null

mkdir -p "$OUTPUT" "$ROOT/resources"

if [ ! -f "$GABBRO_FRAME" ]; then
  GABBRO_FRAME="$TEMP_DIR/repebble-gabbro.png"
  curl --fail --silent --show-error --location \
    --output "$GABBRO_FRAME" \
    "https://apps.repebble.com/images/screenshot_slider_background_gabbro.png"
fi
if [ ! -f "$EMERY_FRAME" ]; then
  EMERY_FRAME="$TEMP_DIR/repebble-emery.png"
  curl --fail --silent --show-error --location \
    --output "$EMERY_FRAME" \
    "https://apps.repebble.com/images/screenshot_slider_background_emery_v2.png"
fi

rsvg-convert --width 144 --height 144 \
  --output "$OUTPUT/icon-large.png" "$SOURCE/icon.svg"
rsvg-convert --width 80 --height 80 \
  --output "$OUTPUT/icon-small.png" "$SOURCE/icon.svg"
node "$ROOT/scripts/embed_store_banner_images.js" \
  "$SOURCE/marketing-banner.svg" "$TEMP_SVG" \
  "$ROOT/screenshots/store/gabbro/01-readiness.png" \
  "$ROOT/screenshots/store/emery/02-sleep-last-night.png" \
  "$GABBRO_FRAME" "$EMERY_FRAME"
rsvg-convert --width 720 --height 320 \
  --output "$TEMP_BANNER" "$TEMP_SVG"
cp "$TEMP_BANNER" "$OUTPUT/marketing-banner.png"

# Pebble launcher artwork must remain an exact three-color bitmap: opaque
# black, opaque white, and transparent. Draw it directly on the 25 px grid so
# antialiasing cannot introduce unsupported gray edge pixels.
magick -size 25x25 xc:none +antialias \
  -fill black -draw 'circle 12,12 12,0' \
  -fill white -draw 'circle 12,12 12,2' \
  -fill black -draw 'circle 12,12 12,5' \
  -fill white -draw 'circle 12,12 12,7' \
  -fill black -draw 'circle 12,12 12,10' \
  -define png:color-type=6 "$MENU_ICON"

magick identify "$OUTPUT/icon-small.png" "$OUTPUT/icon-large.png" \
  "$OUTPUT/marketing-banner.png" "$MENU_ICON"
