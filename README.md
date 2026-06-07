# Canadian Tidemaps

A PebbleOS / re-Pebble watch app that shows Canadian tide predictions for a single
station, using the [DFO IWLS API](https://api-iwls.dfo-mpo.gc.ca/swagger-ui/index.html).

Inspired by [jashyotes/us-tidemaps](https://github.com/jashyotes/us-tidemaps), adapted
for Canadian stations.

Target: Pebble Time 2 (`emery`, 200x228, 64-color). Also builds for `basalt`, `chalk`,
`diorite`.

## Project layout

- `src/c/` — watch app (C)
- `src/pkjs/` — PebbleKit JS (DFO API client, AppMessage chunker)
- `docs/config/` — companion config page (static HTML/JS, served via GitHub Pages)
- `docs/superpowers/specs/` — design doc
- `docs/superpowers/plans/` — milestone plan

## Build

Requires the [Pebble SDK](https://developer.repebble.com/docs/).

```
pebble build
pebble install --emulator emery   # or basalt/chalk/diorite
```

## Companion config page

The config page is served from `docs/config/` via GitHub Pages at
`https://tills13.github.io/canadian-tidemaps/config/`. That URL is hardcoded in
`src/pkjs/index.js`. Enable GitHub Pages for the `main` branch, `/docs` folder.

## UI

- **Header:** station name (left), `24h` / `48h` window label (right)
- **Graph:** tide curve with dashed vertical line at `now`
- **Stats:** current tide, next high (value + time), next low (value + time)
- **Buttons:** Select toggles zoom 24h↔48h, Up/Down pans the visible window within
  the cached ±24h series, Back exits.

## Data flow

1. User picks a station in the companion config page → pkjs persists + pushes to watch
2. Watch sends `FETCH_TIDES` → pkjs fetches ±24h of `wlp` predictions from DFO
3. pkjs downsamples to 30-min resolution, chunks as int16 cm via AppMessage
4. Watch reassembles, persists, renders

See [`docs/superpowers/specs/2026-06-06-canadian-tidemaps-design.md`](docs/superpowers/specs/2026-06-06-canadian-tidemaps-design.md)
for the full design.
