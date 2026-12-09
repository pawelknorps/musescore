# Bridge protocol (draft v0)

Contract between MuseScore (in-tree primitives) and everything out-of-tree (MCP bridge, piano roll,
practice mode). Transport: **WebSocket**, JSON text frames, one connection per client. Everything is
`{"type": ..., ...}`. Unknown types are ignored, not fatal. Draft: Cut 1 of the piano roll depends on
`score`, `position`, `liveNote`, `seek`.

## Client → server (requests)

| type | fields | purpose |
|---|---|---|
| `hello` | `client`, `protocol`, `token` | handshake; server replies `hello` + `score` |
| `score.get` | — | request full score dump |
| `transport.play` / `transport.stop` | — | transport control |
| `transport.seek` | `ms` (int, **milliseconds**) | scrub/seek; server replies `position` |
| `transport.loop` | `fromMs`, `toMs` or `null` to clear | loop selection |
| `transport.speed` | `multiplier` (0.25–2.0) | playback speed |
| `mixer.set` | `trackId` (int or string), `mute`, `solo`, `volume` (0.0–1.0) | per-instrument mix |
| `metronome.set` | `enabled` | metronome on/off |

All timestamps are **milliseconds**, never microseconds. Default bridge endpoint is
`ws://127.0.0.1:8766` (the QML plugin channel on 8765 is a different thing).

Requests may carry an optional `"id": <int>`. If present, the server echoes it in the corresponding
reply/event (`hello`, `score`, `position`, `error`), giving clients correlation without a second
protocol. Clients that omit `id` must tolerate ordering-only correlation (one outstanding request at
a time) — that is what `mcp-musescore` does today.

Requests are fire-and-forget unless the type defines a reply. `seek` must be idempotent and clamped
to the score range.

## Server → client (events)

| type | fields | purpose |
|---|---|---|
| `hello` | `app`, `version`, `protocol` | handshake reply |
| `score` | `division`, `measures`, `notes[]`, `tracks[]` | full dump after `hello`/`score.get` |
| `position` | `ms`, `tick`, `bar`, `beat`, `playing` | ~30 Hz while playing, plus on seek |
| `liveNote` | `pitch` (0–127), `velocity` (1–127), `on` (bool), `trackId`, `staff` | realtime MIDI input / preview |
| `transport` | `playing`, `loopFromMs`, `loopToMs`, `speed` | state changes |
| `error` | `code`, `message` | recoverable protocol errors |

### `score` note shape

```json
{ "id": "n42", "pitch": 60, "startTick": 960, "durationTicks": 480,
  "startMs": 1000, "durationMs": 500, "voice": 0, "staff": 0, "trackId": 1,
  "hand": "right", "velocity": 80 }
```

Envelope: `{ "type": "score", "division": 480, "tempoMap": [{"startTick": 0, "bpm": 120}],
"measures": [{"index": 0, "startTick": 0, "durationTicks": 1920}],
"tracks": [{"trackId": 1, "name": "Piano", "staffs": [0, 1]}], "notes": [...] }`

- `tempoMap` is required; `startMs`/`durationMs` are derived from it and must be recomputed when
  tempo changes. Clients may ignore the ms fields and integrate ticks against `tempoMap`.
- `measures` gives the grid for rulers, loop snapping and practice ranges.
- `tracks` maps `trackId` to display name and staves; `hand` is per note.
- There is **no pause message**: `transport.stop` is pause. Setting a loop does not start playback.

- `startTick`/`durationTicks` are authoritative (tempo-independent); `startMs`/`durationMs` are a
  convenience computed from the current tempo map and must be recomputed when tempo changes.
- `id` is opaque and only stable within one `score` dump. Cut 1 must not rely on it for edits;
  Cut 2 needs a stability guarantee from the server (todo before editing ships).
- `hand` is `"right" | "left" | null` (null when the stave is not part of a piano-like instrument).

## Requirements on the MuseScore side (in-tree primitives)

1. `liveNote` comes from `INotationMidiInput` (`liveNotesChanged`), not from `originEvents` — it must
   fire for notes being recorded, before they are written to the score.
2. `position` must be emitted from playback position changes, not polled by the client; 30 Hz is
   plenty and more is wasted.
3. `seek` maps to the playback controller seek; the reply `position` confirms the clamp.
4. The dump must not block the UI thread for large scores — chunk `score.notes` if >50k notes.

## Security

Bind to `127.0.0.1` only, require a token in the `hello` frame (generated at app start, written to a
local file the bridge reads), and check the `Origin` header. A localhost WebSocket without a token
lets any web page drive the editor.

## One server, many clients

The server lives **inside MuseScore** and is the only implementation. Clients connect directly:
`mcp-musescore` (agent tooling) and `musescore-pianoroll` (visual editor). A client may relay events
to other clients, but never opens its own listening socket for MuseScore state. Any second server is
a bug, not a feature.
