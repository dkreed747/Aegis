# Handoff: Aegis Robotic Mission Console

## Overview
Aegis is a web-native mission view console for a UMAA surface/subsurface vehicle on an RTI Connext DDS network (C++ backend). It replaces a Python/Tkinter tool that replayed RTI Recording Service SQLite logs. The console is **view-only** (no commanding), supports **Live** (real-time DDS) and **Replay** (recorded log with scrubber) modes, and targets test engineers debugging UMAA topics plus leadership/demo audiences, on laptops and large ops displays. A key requirement carried over from the old tool: the layout must **resize gracefully at any viewport size**.

## About the Design Files
The files in this bundle are **design references created in HTML** — interactive prototypes showing intended look and behavior, not production code to copy directly. The task is to **recreate these designs in your target frontend environment** (e.g. React/TypeScript talking to the C++ backend over WebSocket) using your own established patterns and libraries — or, since this is a greenfield frontend, whichever framework you choose. The `.dc.html` files render in this design tool's runtime; treat them as the visual/behavioral spec, inspect them for exact values, but do not ship them.

- `Aegis Console v3.dc.html` — **the final design.** Implement this one.
- `aegis-world.js` — the `<aegis-world>` 3D world-view web component (three.js r121 + OrbitControls globals from `vendor/`). Reference for the production three.js scene — see §5.2.
- `vendor/` — vendored `three.min.js` (r121) and `OrbitControls.js` so the design runs fully offline.
- `archive/` — v1 (first layout study) and v2 (Nocturne-styled minimal pass) kept for design history only.

## Fidelity
**High-fidelity.** Colors, typography, spacing, and interactions in v3 are final and should be recreated pixel-faithfully. All values below are exact.

## Global frame

Full-viewport vertical flex: header (42px) → map region (flex 1) → bottom timeline bar. `min-height: 600px` on the root; below that the page scrolls vertically rather than clipping (`html,body { overflow: hidden auto }`). Base font: `'Segoe UI', system-ui, -apple-system, sans-serif`, 13px. Coordinates/filenames/numeric IDs use `Consolas, ui-monospace, monospace`.

### Theming
Two themes via CSS custom properties on the root element (`data-theme="dark" | "light"`), toggled by a sun/moon icon button in the header. Persist the choice (localStorage).

| Token | Dark | Light |
| --- | --- | --- |
| `--bg` (app ground) | `#0e0f12` | `#f2f3f5` |
| `--surface` (cards/popovers) | `#17181c` | `#ffffff` |
| `--border` | `#282a30` | `#d8dade` |
| `--text` | `#e8e9ec` | `#1c1e22` |
| `--muted` (labels) | `#9aa0a8` | `#5f6470` |
| `--faint` (fainter labels) | `#686d75` | `#9aa0a8` |
| `--btn` (control fill) | `#24262b` | `#e6e8ec` |
| `--btn-hover` | `#2f3238` | `#d9dce2` |
| `--green` (keep-in, OK, LIVE, progress) | `#31c46c` | `#1a9e50` |
| `--red` (keep-out, stale, remove) | `#e5534b` | `#cc3b33` |
| `--blue` (vehicle, track, waypoint-next, drop target) | `#58a6ff` | `#2f6fbd` |
| `--amber` (contacts, partial-health) | `#d9a13f` | `#a87616` |
| `--map-bg` | `#0a0b0d` | `#e9ebee` |
| `--ink` (map linework, as `R G B` triplet used via `rgb(var(--ink) / a)`) | `232 233 236` | `28 30 34` |

Semantic color rules: **green = keep-in / healthy / live**, **red = keep-out / stale**, **blue = ownship (vehicle, breadcrumb, next waypoint)**, **amber = contacts / degraded**. Status words are colored text (weight 600), never filled pills.

Radii: 4px (controls), 6px (cards/popovers). Popover shadow: `0 8px 24px rgba(0,0,0,0.45)`. Floating rail cards: `background: color-mix(in srgb, var(--surface) 88%, transparent)` + `backdrop-filter: blur(8px)` + 1px `--border`.

## Screens / Views

One screen with floating panels. All overlays float above a full-bleed 2D map.

### 1. Header bar (42px, border-bottom 1px `--border`)
Left → right, 14px gaps, 14px side padding:
- **AEGIS** wordmark — 14px, weight 600, letter-spacing 0.12em.
- **Vehicle selector** — `UUV-01 · Ranger` + caret, 12px `--muted`. (Design assumes usually one vehicle, occasionally more — this dropdown is the multi-vehicle entry point.)
- **LIVE / REPLAY segmented control** — 1px border, 4px radius; selected segment: `--btn` fill, `--text`, weight 600; unselected: transparent, `--muted`. 11.5px, letter-spacing 0.06em. All header controls are `flex: none` so they never shrink/clip.
- *(spacer)*
- **Data sources badge** — dot (7px, amber when partial, green when all fresh, red when majorly stale) + `8 / 16 sources` + caret; `--btn` fill. Opens the Data Sources popover.
- **Theme toggle** — 28px square icon button (Phosphor `sun`/`moon`).
- **UTC clock** — 11.5px, tabular-nums.

### 2. Data Sources popover (topic health)
320px, anchored under the badge, right-aligned. Header row: "DATA SOURCES" (11px, 0.1em tracking, weight 600, `--muted`) + right-aligned hint "age since last sample" (10.5px `--faint`). One row per UMAA topic: 6px status dot (green fresh / red stale), monospace topic name (11px), right-aligned age (`0.04 s`, tabular-nums; `—` and red when never received). Topics from the prototype: GlobalPose, Speed, Velocity, SASStatus, SASConfig, Contact, RouteObjective, RouteObjectiveWaypoints, SearchObjective, DriftObjective, WaterZoneConditional, GlobalVector, BatteryStatus, GPSFix, CTDStatus, CommsLink. The set must be config-driven — it varies per vehicle/mission.

### 3. 2D map (primary view, fills remaining space)
ENU plan view on `--map-bg`. In production use a real map engine (MapLibre GL was assumed; must work fully offline). Map furniture:
- Grid lines `rgb(var(--ink) / 0.06)` with ENU coordinate labels (`N300`, `E-100`…) in 9px Consolas at `rgb(var(--ink) / 0.3)`, left and bottom edges.
- **Bottom-left readout pill**: cursor lat/lon + grid scale (`42.224660, -80.064041 · grid 100.0 m`), 11px Consolas `--muted` on 82%-opacity `--map-bg`.
- **Water zones**: keep-in = solid `--green` 1.5px outline, fill green at 6% alpha; keep-out = dashed (`6 4`) `--red` 1.5px outline, fill red at 7% alpha. **No text labels by default.** When a zone is selected in the Water Zones panel: 3px outline, fill alpha +2–3%, and the zone NAME appears centered in the zone (15–17px, weight 600, letter-spacing 3px, zone color).
- **Planned route**: dotted `rgb(var(--ink) / 0.3)` 1.5px polyline; waypoints are 4.5px unfilled circles — next waypoint `--blue` with `WP3` label, passed/future waypoints in ink at 0.4/0.3 alpha, unlabeled.
- **Breadcrumb track**: solid `--blue` 2px round-capped polyline ending at the vehicle.
- **Ownship**: blue arrowhead (`M0,-11 L7,9 L0,4 L-7,9 Z`) rotated to heading, with a 16px-radius 35%-alpha blue ring.
- **Contacts**: amber diamond outline + `C-2` label.
- Z-order: basemap → overlays (GeoTIFF/tiles/charts) → zones → route → breadcrumb → vehicle/contacts → selection highlights.

### 4. Overlays widget + popover (map top-left)
Button: `Overlays · N on` (stack icon), 28px tall, `--surface` fill. The count includes built-in AND user-added sources. Popover (280px):
- Header: "MAP OVERLAYS" + connectivity indicator (`● online` in green; when offline, gray with ONLINE sources disabled).
- One row per source: checkbox (Phosphor `check-square` green / `square` faint), name (12px), source detail line (10px Consolas `--faint`, ellipsized — e.g. `site_survey_2026-07.tif · GeoTIFF`), badge `LOCAL` (faint) or `ONLINE` (green). User-added rows get an ✕ remove button (faint → red on hover).
- Built-in demo sources: Site survey (GeoTIFF, on), Bathymetry (GeoTIFF, off), Nautical chart (NOAA ENC tiles, ONLINE, off).
- Footer (top border): **"+ Add tile service"** → inline form: "Tile URL template" text input (monospace, placeholder `https://…/{z}/{x}/{y}.png`), "Auth token / credentials (optional)" masked input, Add / Cancel buttons. Add creates an ONLINE source named after the URL hostname.
- Hint line: "or drop a .tif / .geotiff on the map".

**Drag & drop**: dragging files over the map shows an inset 2px dashed `--blue` rounded border with a centered card "Drop GeoTIFF to add map overlay" (file-arrow-down icon). Dropping `.tif/.tiff/.geotiff` files adds each as a LOCAL source, enabled, and opens the popover. Other file types are ignored. *(Implementation decision left open: parse GeoTIFF in-browser (geotiff.js) vs upload to the C++ backend for tiling. Offline operation is a hard requirement, so local files must work with no network.)*

### 5. Floating module rail (map top-right)
- **Show/hide widget**: 28px icon button pinned at top-right (Phosphor `sidebar-simple`; `caret-left` when hidden). Hiding removes the whole rail for an unobstructed map.
- Rail: 290px wide, from y=48 to bottom-12, scrollable, 8px gaps. Cards are the translucent blurred surface described above.
- **Card pattern (the modularity contract)**: every module is a collapsible card with a header row — title (10.5px, 0.1em tracking, weight 600, `--muted`), a one-line summary shown **only when collapsed** (10.5px `--faint`, tabular-nums), and a caret. Body padding `2px 12px 12px`. Modules are registered in an ordered list; adding a future module = adding one entry. **Modules, channels, objectives, and data sources are the four extension points — keep each config/plugin-driven.**

Modules in order:

1. **TELEMETRY** (open; collapsed summary `7.6 m · 0.20 m/s · 356.6°`). Two-column grid, 9px×14px gaps. Cell = label (10.5px `--faint`) over value (14.5px, tabular-nums) with inline unit (10.5px `--muted`). Fields: Latitude °, Longitude °, Heading °T, Speed (SOG) m/s, Depth m, Alt above floor m, Roll °, Pitch °, Nav age s.
2. **WORLD VIEW · 3D** (open). Inset viewport (1px border, 4px radius, `--map-bg` fill) hosting the `<aegis-world>` three.js scene, with an **Expand** button in the card header. The scene (see `aegis-world.js`): themed background + fog; translucent water-surface plane at y=0 with a faint grid; gently-undulating seafloor plane at vehicle depth+altitude; vehicle model (capsule hull, twin side pods, prop, tower, elevator — recreated from the user's uuv-visualization reference model, with body-axes helper) driven by roll/pitch/yaw attributes (rotation order YZX: y=−yaw, z=pitch, x=roll); blue breadcrumb curve behind the vehicle; dashed white planned route ahead with torus waypoint rings (next ring brightest); dashed vertical depth (to surface) and altitude (to floor) reference lines with sprite labels (`7.6 m`, `10.4 m`); amber wireframe contact marker with `C-2` sprite label; OrbitControls with damping (min 4, max 140). Attributes: `theme`, `pitch`, `roll`, `yaw`, `depth`, `altitude` — all live-updatable.
   **Expand**: opens a near-fullscreen overlay (backdrop over the console) with the same scene at full size, a header row (`WORLD VIEW · 3D`, close button) and Escape-to-close. The card and overlay are separate component instances.
   **Lifecycle notes learned in prototyping (important for production too)**: (a) free the WebGL context on real unmount — repeated expand/collapse otherwise exhausts the browser's ~8-context limit and older canvases go black; (b) tolerate DOM moves — disconnect can fire after reconnect, so defer teardown a tick and restart the render loop if still attached; (c) don't assume `THREE.OrbitControls` stays attached to the global if scripts hot-reload (not a concern with a real bundler).
3. **OBJECTIVE** (open; collapsed summary `46% · ETA 14:31Z`). Title row `RouteObjective · R-104` (12.5px, 600) + status word `EXECUTING` (green). 3px progress bar (`--btn` track, `--green` fill). Meta row: `Leg 3 of 5` / `ETA 14:31Z`. Waypoint list: WP id (10.5px, 600; blue = next, faint = passed, muted = future), monospace lat/lon, ETA (blue for next). Objective types vary (Route/Search/Drift…) — render generically.
4. **WATER ZONES** (collapsed; summary `1 keep-in · 1 keep-out`). One row per zone, clickable: name (12.5px, 600), type word `KEEP-IN` (green) / `KEEP-OUT` (red), then Ceiling / Floor value pair. **Ceiling and floor are each expressed as either "N m depth" (below sea level) or "N m above floor" (altitude above seafloor)** — e.g. ALPHA: ceiling `0 m depth`, floor `2 m above floor`; BRAVO: ceiling `3 m depth`, floor `15 m depth`. Clicking a row selects it (row gets `--btn` fill) and highlights + labels the zone on the map; clicking again (or another row) deselects.
5. **PAYLOADS** (collapsed; summary `SAS · SURVEY`). Generic payload list — SAS is just the first payload. Per payload: name + status word (`ACTIVE` green / `OFFLINE` faint), then a 2-column key/value grid (SAS: State=SURVEY, Config=HF · 900 kHz; CTD shown offline with `—` values). New payload types plug in as list entries.

### 6. Bottom bar: timeline + channels drawer (border-top 1px `--border`)
Always-visible row: mode indicator + start time + timeline + end time + **Channels** button.
- **Live mode**: pulsing green dot + `LIVE` (10px, 600, 0.08em); timeline shows elapsed extent in green on a `--btn` track (2px tall) with a 2×10px playhead.
- **Replay mode**: three 24px transport buttons (skip-back, play, skip-forward) replace the LIVE chip; timeline becomes a scrubber (click/drag to seek).
- **Channels button** toggles the drawer (chart-line icon + caret).

Drawer:
- **Chip row** — one toggle chip per channel: 4px radius, 1px `--border`; active = `--btn` fill, `--text`, plus a 7px square swatch in the channel's trace color; inactive = transparent, `--faint`, gray swatch.
- **Channel set (exact)**: Roll, Pitch, Yaw, RollRate, PitchRate, YawRate, Speed over ground, Speed through water, Depth, Altitude, Surge, Sway, Heave.
- Trace colors: Roll `#31c46c`, Pitch `#58a6ff`, Yaw `#d9a13f`, RollRate `#7fe0a8`, PitchRate `#8cc2ff`, YawRate `#ecc57e`, SOG `#b28fe0`, STW `#d0b3f0`, Depth `#e5788c`, Altitude `#9aa0a8`, Surge `#5fc9d8`, Sway `#3aa8b8`, Heave `#86dae6`.
- **Lanes** — one sparkline lane per active channel in a responsive grid (`repeat(auto-fit, minmax(220px, 1fr))`, 8×24px gaps). Lane: header (channel name 9.5px `--faint` left, latest value right, tabular-nums), 48px-tall plot, faint zero/midline at `rgb(var(--ink) / 0.08)`, 1.5px trace. Production: time-synced x-axes, hover crosshair with value readout, and shared time cursor with the scrubber.

## Interactions & Behavior
- **Popover discipline**: vehicle selector, data-sources, and overlays popovers close on outside click and Escape; opening one closes the others. Escape also closes the expanded 3D overlay (overlay first, then popovers).
- **Vehicle selector**: dropdown listing vehicles with status dot + word (`ACTIVE` green / `OFFLINE` faint); picking a vehicle updates the header; picking an offline one shows a toast ("… has no live telemetry").
- **Replay transport**: play/pause button (icon swaps), skip ±5%, click-drag scrubbing anywhere on the timeline track; the left time label tracks the playhead between recording start/end. Scrubbing while in LIVE shows a toast ("Switch to REPLAY to scrub the timeline"). Switching to LIVE stops playback. Replay position should persist (URL or localStorage) across reloads.
- **Toasts**: bottom-center, `--surface` card, ~2.4s auto-dismiss, pointer-events none. Used for: offline vehicle pick, LIVE-scrub hint, "Added N overlays", "Only .tif / .geotiff files can be overlaid", "Enter a tile URL template first".
- LIVE/REPLAY switch swaps the bottom-bar left cluster and timeline semantics.
- Hover states: buttons/fills go to `--btn-hover`; icon-buttons also brighten text to `--text`; ghost rows tint `--btn`. Keyboard focus: 2px `--blue` outline, offset 2, via `:focus-visible` (implemented in the mock).
- Drag/drop per §4. Stale topics: dot turns red and age shows `—` or red text once age exceeds per-topic threshold.
- Resize: header controls are non-shrinking; rail is fixed-width; map absorbs all remaining space; lanes reflow by grid; below 600px height the page scrolls. No fixed overall canvas anywhere.

## State Management
Client state observed in the mock (map to your store):
`mode` (live/replay), `theme`, `healthOpen`, `layersOpen`, `vehOpen`, `vehicle`, `railOpen`, `plotsOpen`, `worldExpanded`, `modOpen{telemetry,world,objective,zones,payloads}`, `selectedZone` (id|null), `chan{<13 channels>: bool}`, `layerOn{<built-ins>}`, `customLayers[] {id, type: 'tiff'|'service', name, source, badge, on}`, `addOpen` + form fields, `dragging` (drop target visible), `playing` + `playPct` (replay transport), `toast` (transient message).

Data feeds (from C++ backend, e.g. WebSocket bridge over DDS): vehicle pose/kinematics (~24 Hz), topic-health table (name, age, staleness), objective + waypoints + ETAs, water zones (type, polygon, ceiling/floor with reference frame), payload statuses, contacts, channel time series (live ring buffer; full range in replay), replay clock/extent.

## Design Tokens
See the theming table above (colors) plus: font stack `'Segoe UI', system-ui`; mono `Consolas, ui-monospace, monospace`; type sizes 9/9.5/10/10.5/11/11.5/12/12.5/13/14.5px with weight 600 for emphasis (never bolder); tracking 0.06–0.12em on uppercase labels; radii 4/6px; borders 1px `--border`; popover shadow `0 8px 24px rgba(0,0,0,0.45)`; pulse animation on LIVE dot (2s opacity 1→0.35).

## Assets
- Icons: **Phosphor Icons** (regular weight) — caret-up/down/left, sun, moon, stack, sidebar-simple, chart-line, skip-back, play, skip-forward, plus, x, square, check-square, file-arrow-down. No raster assets; all map/3D graphics are drawn.

## Files
- `Aegis Console v3.dc.html` — final hi-fi design (implement this).
- `aegis-world.js` + `vendor/` — the working 3D world-view component and its offline three.js dependencies.
- `archive/Aegis Console v2.dc.html` — minimal floating-panel pass in the Nocturne design system (superseded styling; the modular-card pattern originated here).
- `archive/Aegis Console v1.dc.html` — first layout study (docked panels, telemetry strip).

## Known open items (next design/engineering decisions)
1. GeoTIFF pipeline: in-browser decode vs backend tiling.
2. Offline behavior for ONLINE overlay sources (disable + cached tiles?).
3. Shared y-axis/unit grouping for rate channels; hover crosshair spec.
4. Multi-vehicle presentation beyond the header selector.
5. Real seafloor relief in the 3D scene from loaded bathymetry overlays.
