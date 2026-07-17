<p align="center">
  <a href="https://apps.repebble.com/861415a105c74b7cb81ae436">
    <img src="store-assets/marketing-banner.png" alt="RingView for Pebble" width="720">
  </a>
</p>

# RingView for Pebble

RingView is an independent interactive Pebble app and phone companion for recent Oura readiness, sleep, activity, heart-rate, and stress summaries. It targets Pebble Round 2 (`gabbro`) and Pebble Time 2 (`emery`).

RingView is not affiliated with or endorsed by Oura Health Oy. It is a compact companion display, not a replacement for Oura products or a medical device.

[Download on the Pebble App Store](https://apps.repebble.com/861415a105c74b7cb81ae436)

## Architecture

```text
Native Pebble C watchapp
    ⇅ compact AppMessage integers + request IDs
PebbleKit JS on the paired phone
    ⇅ HTTPS Authorization: Bearer …
Oura API v2

Embedded phone-side settings page (data: URL)
    → Oura client-side OAuth implicit flow
    → pebblejs://close token fragment
    → phone-side localStorage

Static GitHub Pages site
    → product, privacy, and terms pages only
```

The bearer token never goes to the watch and is never logged. The watch persists only compact display-ready values: current scores and durations, seven daily history points, 48 half-hour heart-rate buckets, a data date, and the last successful phone fetch time. API failures retain that last valid display. The watch initiates refreshes on startup, phone reconnection, successful configuration, and every three hours while the app is running; PebbleKit JS does not continuously poll.

The native UI uses one Pebble `Window` for the metric overviews and a second stacked `Window` for details. PebbleOS therefore owns the drill-in transition and navigation stack, while RingView state remains separate from rendering.

## Watch controls

Hardware buttons and touch gestures are equivalent. Gestures use natural content movement: swiping upward advances to the next item, while swiping downward returns to the previous item.

| Action | Button | Touch |
| --- | --- | --- |
| Previous metric/detail | Up | Swipe down |
| Next metric/detail | Down | Swipe up |
| Open details | Select | Swipe left |
| Return from details / close from overview | Back | Swipe right |

Short taps are intentionally ignored. Watches without active touch input retain complete hardware-button control.

## Prerequisites

- Pebble SDK 4.17
- `pebble-tool` 5.0.32 or newer (developed with 5.0.39)
- Node.js 22 or newer for the test suite and shared-key generator
- A registered Oura API application
- ImageMagick, librsvg (`rsvg-convert`), and `curl` for store artwork

Check the local toolchain:

```sh
pebble --version
node --version
```

## Project setup

Install the empty Node dependency set and generate the shared protocol keys:

```sh
npm install
npm run generate
```

No application secret is used. Do not add an Oura client secret to this repository, the static site, PebbleKit JS, or GitHub Actions.

## Oura application registration

Register the application with these values:

| Field | Value |
| --- | --- |
| Display name | `RingView` |
| Contact | `ringview@winans.io` |
| Website | `https://ringview.winans.io/` |
| Privacy | `https://ringview.winans.io/privacy/` |
| Terms | `https://ringview.winans.io/terms/` |
| Redirect | `pebblejs://close` |
| Scope | `daily` and `heartrate` |

The redirect has no trailing slash or fragment. Oura appends the access token as the URL fragment, and the Pebble mobile app intercepts the `pebblejs://close` scheme before passing the response to PebbleKit JS.

The registered public client ID and redirect are configured in `src/pkjs/oauth.js`. Leave `response_type=token`, `scope=daily heartrate`, and the exact redirect URI unchanged. This client-side-only flow returns the token in the callback URL fragment and provides no refresh token; users must reconnect after roughly 30 days.

## Build and test

```sh
npm test
pebble build
```

`npm test` runs JavaScript tests for OAuth parsing, embedded-page generation, auth/cache storage, summary reduction, disconnect handling, and stale phone-response suppression, followed by host-compiled C tests for protocol validation, request correlation, persistence semantics, and error states.

The Pebble build invokes `scripts/generate_shared.js`, which derives both `src/c/protocol.generated.h` and `src/pkjs/protocol.generated.js` from `package.json` and packages the readable files in `src/settings/` as `src/pkjs/config_page.generated.js`.

## Embedded settings and OAuth

A normal build has no runtime website dependency. When a user opens RingView's settings in the Pebble mobile app, PebbleKit JS creates a small self-contained `data:` URL with Connect, Reconnect, and Disconnect and delete actions. The page is maintained as normal HTML, CSS, and browser JavaScript under `src/settings/`, then embedded during the build.

Before opening the page, the companion generates a 192-bit state with Web Crypto when available. Core's current PKJS WebView does not expose Web Crypto, so RingView falls back to HMAC-SHA-256 seeded by Pebble's app-specific opaque account/watch tokens, a persistent monotonic counter, time, and fresh runtime jitter. The returned state is exact-match validated, single-use, and expires after 15 minutes. Platform tokens and OAuth state are never logged or sent to the watch.

Oura redirects successful authorization to `pebblejs://close#…`. Pebble supplies that fragment to the companion's `webviewclosed` handler, which verifies the state, bearer token type, required scopes, and lifetime before storing the token. The token is never included in the embedded page, sent through AppMessage, or logged.

## Static site

The dependency-free `site/` directory contains only the public landing page, privacy policy, and terms required for the Oura application registration. It has no JavaScript, callback route, OAuth behavior, analytics, trackers, cookies, or backend calls. RingView authorization never passes through the hosted site.

## Emulator

Build, reset one platform’s emulator state, install, launch, and capture a screenshot:

```sh
npm run emulator -- --platform gabbro start
npm run emulator -- --platform emery start
```

Other commands:

```sh
npm run emulator -- --platform gabbro launch
npm run emulator -- --platform gabbro shot /tmp/ringview-gabbro.png
pebble emu-app-config --emulator gabbro
pebble logs --emulator gabbro
```

The emulator can exercise the watch UI, navigation, not-connected behavior, and AppMessage fixtures. Complete live OAuth testing uses a physical phone because the registered redirect is the Pebble mobile app's `pebblejs://close` scheme.

## Store artwork

Generate the 80×80 and 144×144 store icons, the 720×320 marketing banner, and the 25×25 monochrome launcher icon with:

```sh
sh scripts/generate_store_assets.sh
```

The editable SVG sources are in `store-assets/source/`. The banner composes the real native screenshots inside RePebble's current Gabbro and Emery device frames, while the launcher icon is drawn directly on the 25-pixel grid using only opaque black, opaque white, and transparency. Third-party frame PNGs are ignored by Git and fetched from their canonical RePebble URLs when no local cache is present.

Build the deterministic health-data fixture and capture five curated native
screenshots for each store platform with:

```sh
npm run emulator -- --platform gabbro store-gallery screenshots/store/gabbro
npm run emulator -- --platform emery store-gallery screenshots/store/emery
```

Submission metadata, copy, release notes, and the exact upload set are in
`docs/STORE_LISTING.md`.

## GitHub Pages deployment

`.github/workflows/pages.yml` uses GitHub’s official `configure-pages`, `upload-pages-artifact`, and `deploy-pages` actions to deploy `site/`.

1. Push the repository to GitHub.
2. In **Settings → Pages**, select **GitHub Actions** as the source.
3. Run **Deploy static site to Pages** or push a site change to `main`.
4. Verify `https://nicell.github.io/ringview-pebble/` first.

OAuth does not depend on this deployment.

### Add `ringview.winans.io` later

After the standard Pages deployment works:

1. Add `ringview.winans.io` as the custom domain in the repository’s Pages settings.
2. Create a DNS `CNAME` record for `ringview.winans.io` pointing to `nicell.github.io`.
3. Wait for GitHub’s DNS check, then enable **Enforce HTTPS**.
4. Verify the product, privacy, and terms routes through the custom domain.

## Privacy and deletion behavior

The access token, granted scopes, calculated expiration time, and minimal cached summaries are stored only in phone-side PebbleKit JS `localStorage`. That storage can survive uninstall/reinstall. In the Pebble mobile app, users open RingView's settings and choose **Disconnect and delete** to request token revocation and remove all RingView token and cached-data keys. The companion then tells the watch to clear its last-known display cache on the next connection; uninstalling the watchapp also removes its Pebble persistence.

The hosted site has no analytics, advertising, trackers, cookies, or backend. It is not involved in normal authorization or API requests. API requests go directly from the paired device to Oura. See `site/privacy/` and `site/terms/` for the published policies.

## Repository layout

```text
src/c/             native state, protocol, persistence, rendering, lifecycle
src/pkjs/          phone auth storage, embedded-page bridge, Oura API, reducer, transport
src/settings/      source HTML, CSS, and browser JavaScript for embedded settings
site/              static product, privacy, and terms pages
scripts/           shared-key generation and deterministic emulator control
tests/             native and JavaScript tests
.github/workflows/ tests and GitHub Pages deployment
```

## Current MVP states

- Not connected
- Loading
- Reconnect required for an expired or rejected token
- Phone disconnected
- No recent Oura daily data
- API update failed while retaining the last valid display

Tokens are expected to expire after approximately 30 days. RingView does not ship or use an Oura client secret and cannot silently refresh a client-side token.

Readiness, Sleep, and Activity use 1–100 progress arcs. Heart Rate uses the latest BPM plus a 48-bucket intraday graph. Stress shows high-stress and high-recovery durations; the public API does not expose an intraday stress series, so its detail view compares seven daily duration pairs.

## License

RingView's original source and artwork are available under the MIT License.
See `LICENSE` and `THIRD_PARTY_NOTICES.md`; third-party names, services, and
device-frame artwork are not included in that grant.
