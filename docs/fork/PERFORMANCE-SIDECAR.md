# Performance sidecar (design spec v0)

Pairs each `.mscz` with a non-destructive record of the raw performance so quantisation can be
undone. Read-only after capture. Not part of the score; never blocks opening it.

## 1. Container — **sidecar file `<score>.perf.json`**

| concern | sidecar next to `.mscz` | entry inside `.mscz` |
|---|---|---|
| move score | lost unless copied together | travels free |
| share/export | lost (export is score-only) | travels free |
| version control | diffable, reviewable | opaque compressed blob |
| corruption blast radius | zero — score untouched | bad entry can break zip/app open |
| other tools read it | any JSON reader / DAW bridge | must unzip first |

**Recommend sidecar.** Keeps the `.mscz` a vanilla upstream file (fork rule: no custom formats),
zero blast radius, diffable, directly readable by piano roll / perfcap / DAW bridge. Weakness is
travel: mitigations — (a) Save-As / move copies the sidecar and warns if it cannot; (b) the sidecar
carries `scoreHint.sha256` + `scoreHint.name` so a moved/renamed pair re-binds on open; (c) export
may bundle both into a zip only when the user asks.

## 2. Coordinate link

Raw capture is ticks-from-capture-start (`captureTick`). Score time is ticks in the score division.
Ticks are tempo-independent, so **tempo edits do not shift tick anchors**; only ms fields go stale
and are re-derived from the live tempo map. Repeats are the real hazard: a capture crossing a repeat
jump makes `captureTick` non-monotonic in score time.

`link` fields:

- `captureStartScoreTick` (int) — score tick where capture began; mapping is
  `scoreTick = captureStartScoreTick + captureTick`.
- `captureStart` — `{measure, tickInMeasure, staff}` for display.
- `anchor` — engraved position of `captureStartScoreTick`:
  `{measureIndex, staff, voice, tickInMeasure, scoreTick}`. Index for UI, `scoreTick` for maths
  (element ids are not stable across dumps — see BRIDGE-PROTOCOL).
- `tempoMap` — snapshot `[{startTick, bpm}]` used to derive ms; a cache, never truth.
- `division` (int) — ticks per quarter the capture assumed.
- `repeatAware` (bool) — v1 requires `false`; capture across jumps is unsupported.

**Breaks on edit:** inserting/deleting measures *before* the anchor moves every later `scoreTick`;
rewrite `captureStartScoreTick` by the delta or mark the sidecar `detached` (no silent re-apply).
Edits *after* the anchor shift content, not the mapping. Tempo change: tick mapping survives, ms is
re-derived; re-timing the performance to a new tempo is a re-apply decision, not a link break.

## 3. Resolution — **MIDI 1.0 7-bit now**

`liveNote` carries 7-bit velocity and no pitch bend / CC; UMP capture needs CoreMIDI MIDI Services on
macOS and is not reachable through the current Qt MIDI path on every platform. Ship 7-bit with an
explicit door for UMP:

- `resolution` — `{format:"midi1", velocityBits:7, controllerBits:7, ump:false}`.
- Future UMP sets `format:"midi2"`, `velocityBits:16`, `ump:true`; readers key off `format` and
  ignore extra fields. Do not fake 16-bit precision now.

## 4. Edits — **independent copy, sidecar never follows**

Sidecar is append-only raw truth. A piano-roll drag edits the score note, not the sidecar; raw timing
stays for a later explicit re-apply. No per-note invalidation (loses the data the sidecar exists for)
and no microtiming scaling (silent, hard to undo). Re-apply is a separate user-initiated action that
copies raw timing onto selected notes.

## 5. Consumer contract

- **Writer:** perfcap only, single writer, at end of capture (temp file + atomic rename).
- **Readers:** piano-roll (raw/ghost layer), DAW bridge, future tools — read-only, never lock.
- Top level: `schemaVersion` (semver string), `producer`, `createdAt`, `scoreHint`, `link`,
  `resolution`, `notes`.
- `scoreHint` = `{name, sha256, ticks}` of the `.mscz` at capture time.
- Forward-compat: readers **ignore unknown fields**, accept same major / any minor, refuse a newer
  major (notice "sidecar from a newer version", no re-apply).
- `notes` is an array of compact arrays, not objects, keeping 30-minute files small:
  `[captureTick, pitch, velocity, durationTicks, channel]`.

## 6. Failure modes

- **Missing** → quantised-only; hide "raw performance" toggle, no error.
- **Corrupt / unparseable** → ignore, warn, leave file untouched; never block score open.
- **Newer major schema** → notice, re-apply disabled.
- **Older minor** → read, upgrade on next write.
- **Score changed** (`sha256`/`ticks` mismatch) → mark `detached`; disable auto re-apply, allow
  manual with confirmation. Never silently bind.
- **Concurrent writes** → single writer + atomic rename; readers see old or new, never torn.
- **Large file** (30 min ≈ 20–40k notes) → compact arrays keep it single-digit MB; stream-write; if
  >16 MB, write `.perf.json.gz` with `compressed:true`.

## 7. Out of scope (v0)

Bidirectional live editing against the sidecar; UMP / 16-bit / per-note CC capture; audio.

## Worked example (trimmed)

```json
{
  "schemaVersion": "1.0",
  "producer": "musescore-realtime/perfcap 0.1",
  "createdAt": "2026-12-09T12:00:00Z",
  "scoreHint": {"name": "Take5.mscz", "sha256": "ab12…", "ticks": 9600},
  "link": {
    "captureStartScoreTick": 0,
    "captureStart": {"measure": 0, "tickInMeasure": 0, "staff": 0},
    "anchor": {"measureIndex": 0, "staff": 0, "voice": 0, "tickInMeasure": 0, "scoreTick": 0},
    "tempoMap": [{"startTick": 0, "bpm": 132}],
    "division": 480,
    "repeatAware": false
  },
  "resolution": {"format": "midi1", "velocityBits": 7, "controllerBits": 7, "ump": false},
  "notes": [
    [0, 60, 88, 470, 0],
    [472, 64, 74, 455, 0],
    [960, 67, 91, 940, 0]
  ]
}
```
