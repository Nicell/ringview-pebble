# Store artwork sources

RingView's icon and banner layout are original project artwork defined in the SVG files in this directory. The banner uses RingView's native emulator screenshots and the device-frame PNGs published by the RePebble app store:

- `repebble-gabbro.png` — `https://apps.repebble.com/images/screenshot_slider_background_gabbro.png`
- `repebble-emery.png` — `https://apps.repebble.com/images/screenshot_slider_background_emery_v2.png`

The frame PNGs are third-party material and are not covered by RingView's MIT
license. They are ignored by Git. `scripts/generate_store_assets.sh` uses a
local copy when present or downloads the canonical files into a temporary
directory. They are used only to present screenshots on their corresponding
Pebble hardware. See `THIRD_PARTY_NOTICES.md`.
