# Canadian Tidemaps — Implementation Plan

Milestone-based plan. Each milestone is a single subagent-sized unit of work.
See `../specs/2026-06-06-canadian-tidemaps-design.md` for the design.

## M0 — Project scaffold (manual, in-context)

- `package.json` with Pebble manifest: UUID, `targetPlatforms`, `messageKeys`,
  `capabilities: ["location", "configurable"]`.
- `wscript` (standard Pebble template).
- Empty source stubs so `pebble build` would succeed.

## M1 — DFO API client (`pkjs`)

- `src/pkjs/dfo.js`: `fetchStations()`, `fetchPredictions(stationId, fromMs, toMs)`.
- Uses `XMLHttpRequest` (PebbleKit JS environment doesn't have `fetch`).
- Returns plain JS objects, no chunking yet.

## M2 — Companion config page

- `docs/config/index.html` + `config.js` + `config.css`.
- Loads station list, caches in `localStorage` (7-day TTL), filters to `wlp` series,
  groups by `chsRegionCode`.
- Search input + grouped select.
- Submits result to Pebble's `return_to` URL.

## M3 — AppMessage transport (`pkjs` + watch C)

- `pkjs/chunker.js`: downsample, encode int16 cm, chunk, send with sequence + ACK.
- `src/c/messaging.{c,h}`: inbox/outbox setup, chunk reassembly into a heap buffer
  exposed via `tide_data`.
- `src/c/tide_data.{c,h}`: series buffer + interpolation + next-extremum search.

## M4 — Watch UI: window + layers

- `src/c/tide_window.{c,h}`: main window with three child layers (header bg, graph,
  stats).
- `src/c/graph_layer.{c,h}`: custom Layer with `.update_proc` that draws axis,
  polyline, dashed `now` line.
- `src/c/stats_layer.{c,h}`: custom Layer for NOW/HIGH/LOW.
- `src/c/main.c`: app init, window push, button click subscribers (Select = zoom,
  Up/Down = pan).

## M5 — Persistence + glue

- `src/c/storage.{c,h}`: load/save station + last series.
- Wire up: on app start → load persisted → request fresh fetch → render.
- "No station configured" placeholder window.

## Subagent dispatch

M1, M2, M3 (`pkjs` half), M4, M5 can mostly be written in parallel against the
contract in the design doc (message keys + storage keys + file layout). I'll
dispatch them as four parallel subagents after M0 is committed, then do a
final integration pass.
