# Canadian Tidemaps — Design

A PebbleOS / re-Pebble watch app that shows tide predictions for a single Canadian
tidal station. Inspired by [jashyotes/us-tidemaps](https://github.com/jashyotes/us-tidemaps),
adapted for the Canadian DFO IWLS API.

Target platform: Pebble Time 2 (`emery`, 200x228, 64-color). Should also build for
`basalt`/`chalk`/`diorite` but emery is the primary target.

## Architecture

Three pieces:

1. **Watch app (C)** — renders UI, handles buttons, stores config + last-good series
   in persistent storage, requests data via AppMessage.
2. **PebbleKit JS (`pkjs`)** — runs in the Pebble phone app. Calls the DFO IWLS API
   over HTTPS, downsamples and chunks the result, sends to the watch via AppMessage.
3. **Companion config page (HTML/JS)** — single static page hosted on GitHub Pages
   from `docs/config/`. Opened via the Pebble phone app's settings button. Fetches the
   station list, lets the user search/select, returns the choice via the Pebble
   config callback URL.

No backend of our own. DFO IWLS is the only network dependency.

## Data flow

### First launch (no station configured)

Watch shows a placeholder: "Open the Pebble app → Settings to pick a station."

### Config flow

1. User opens config page from the Pebble phone app.
2. Page GETs `https://api-iwls.dfo-mpo.gc.ca/api/v1/stations`.
3. Filter to stations whose `timeSeries` includes an entry with `code === "wlp"`
   (Water Level Predictions). Group by `chsRegionCode` (fall back to "Other"), sort
   alphabetically within group.
4. User picks a station. Page submits back to Pebble's config callback URL with
   `{stationId, stationName}` JSON-encoded.
5. `pkjs` receives the config via the `webviewclosed` event, persists it to JS
   localStorage, and pushes `{STATION_ID, STATION_NAME}` to the watch via AppMessage.
6. Watch saves both to persistent storage and triggers a fresh tide fetch.

### Tide data fetch (once per app launch)

1. Watch sends `FETCH_TIDES` with `{STATION_ID}` (pkjs derives the time window from
   `Date.now()`).
2. `pkjs` GETs
   `/api/v1/stations/{id}/data?time-series-code=wlp&from={now-24h}&to={now+24h}`,
   ISO-8601 timestamps in UTC.
3. DFO returns 15-minute predictions: `[{eventDate, value}, ...]`. `pkjs` downsamples
   to ~1 point per 30 minutes (keep every other sample), yielding ~96 points across
   48h.
4. `pkjs` chunks the series into AppMessages with sequence/total markers and sends
   them sequentially, waiting for ACK between chunks.
5. Watch reassembles into a flat in-RAM array, persists it for offline relaunch.
6. Watch derives:
   - **Current tide**: linear interpolation at `now`.
   - **Next high**: first local maximum after `now`.
   - **Next low**: first local minimum after `now`.

If the cached series is older than 48h on relaunch, treat it as missing and refetch.

## Interaction

- **Select (middle)**: toggle the visible window between 24h and 48h — pure zoom, no
  refetch.
- **Up / Down**: pan the visible window's center timestamp by `window_width / 4`.
  Clamped: cannot pan outside the ±24h cached series.
- **Back**: exit.

If the user keeps the app open and the cached window goes stale, v1 just shows what
it has. Closing and reopening triggers a fresh fetch.

## Watch UI

Pebble Time 2 is 200x228 px, 64-color.

```
┌────────────────────────────────────┐
│ HALIFAX              24h          │  header   ~28px
├────────────────────────────────────┤
│                                    │
│           ╱‾‾╲      ╱‾‾╲           │  graph   ~120px
│         ╱     ╲   ╱     ╲          │
│       ╱        ╲ ┊ ╲       ╲       │  dashed vertical line at `now`
│      ╱           ┊          ╲      │  (regardless of pan)
│                                    │
├────────────────────────────────────┤
│ NOW   2.3 m                        │  stats   ~80px
│ HIGH  3.1 m  @ 14:32               │
│ LOW   0.6 m  @ 20:48               │
└────────────────────────────────────┘
```

### Header (~28 px)
- Left: station name, truncated with ellipsis if it overflows.
- Right: `24h` or `48h` label.

### Graph (~120 px)
- X-axis: time. Visible window is `[center − w/2, center + w/2]` where `w` is 24h or
  48h. The `now` marker is a dashed vertical line drawn at `now`'s pixel position
  within the visible window (so it slides off-screen if you pan more than `w/2` away
  from `now`).
- Y-axis: tide height in metres, auto-scaled to min/max of the visible window with
  ~10% padding top/bottom.
- Curve: connected polyline through visible samples, accent color (cyan on emery).
- Background: darker tint to make the curve pop.

### Stats (~80 px)
- Three rows: `NOW`, `HIGH`, `LOW`. Labels in small caps left-aligned, value beside
  label, time right-aligned.
- Units: metres (DFO native), 1 decimal place. Times in 24-hour `HH:MM`.

## AppMessage protocol

All keys declared in `package.json` under `pebble.messageKeys`.

### Watch → Phone

| Key            | Type   | Payload                                       |
|----------------|--------|-----------------------------------------------|
| `FETCH_TIDES`  | string | The station ID to fetch                       |
| `CHUNK_ACK`    | uint32 | Sequence number of the chunk just received    |

### Phone → Watch

| Key             | Type   | Payload                                                              |
|-----------------|--------|----------------------------------------------------------------------|
| `STATION_ID`    | string | DFO station ID (config push)                                         |
| `STATION_NAME` | string | Display name (config push)                                            |
| `SERIES_START` | uint32 | Total chunk count for the upcoming series transfer                    |
| `SERIES_BASE_TS` | uint32 | Unix timestamp (seconds) of the first sample in the series           |
| `SERIES_STEP_S`  | uint32 | Seconds between samples (e.g., 1800 for 30 min)                      |
| `CHUNK_SEQ`     | uint32 | Sequence number of this chunk (0-indexed)                            |
| `CHUNK_DATA`    | bytes  | Packed array of int16 values (tide × 100, i.e. centimetres)          |
| `SERIES_END`    | uint8  | Sentinel: 1 when transfer is complete                                |

Encoding the series as `(base_ts, step_s, int16[])` avoids sending a timestamp per
sample and avoids floats over AppMessage. The watch reconstructs
`time[i] = base_ts + i * step_s`, `value[i] = CHUNK_DATA[i] / 100.0`.

Chunk size: target 64 samples per chunk = 128 bytes; well under the AppMessage inbox
buffer (~2 KB typical).

## Persistent storage (watch)

| Key | Type      | Purpose                                            |
|-----|-----------|----------------------------------------------------|
| 0   | string    | Station ID                                          |
| 1   | string    | Station display name                               |
| 2   | uint32    | Series base timestamp                              |
| 3   | uint32    | Series step seconds                                |
| 4   | bytes     | Series int16 buffer (centimetres)                  |
| 5   | uint32    | Series fetch timestamp (for "is this stale" check) |

## Project structure

```
canadian-tidemaps/
├── README.md
├── package.json                  # Pebble manifest (UUID, capabilities, message keys)
├── wscript                       # Standard Pebble build script
├── .gitignore
├── src/
│   ├── c/
│   │   ├── main.c                # App lifecycle, window stack, button handlers
│   │   ├── tide_window.c/.h      # Main window (header + graph + stats layers)
│   │   ├── graph_layer.c/.h      # Custom Layer: curve + dashed now-line
│   │   ├── stats_layer.c/.h      # Custom Layer: NOW/HIGH/LOW block
│   │   ├── tide_data.c/.h        # Series buffer, interpolation, extremum search
│   │   ├── messaging.c/.h        # AppMessage send/recv, chunk reassembly
│   │   └── storage.c/.h          # Persistent storage
│   └── pkjs/
│       ├── index.js              # Ready event, AppMessage handlers, config callback
│       ├── dfo.js                # DFO IWLS API calls
│       └── chunker.js            # Downsample + chunk + send series to watch
├── docs/
│   ├── config/
│   │   ├── index.html            # Companion config page (GitHub Pages)
│   │   ├── config.js
│   │   └── config.css
│   └── superpowers/
│       ├── specs/2026-06-06-canadian-tidemaps-design.md
│       └── plans/                # Implementation plan
└── resources/                    # Fonts/icons if needed — likely none for v1
```

## Non-goals (v1)

- Multiple stations / favorites — single station only.
- Tide alarms or background wakeups.
- Currents data (`wcsp`/`wcdp` series) — predictions only.
- Heart rate, complications, watchface mode.
- Localization — English only.
- Imperial units toggle — metres only.
- Auto-refresh on long-open sessions.
