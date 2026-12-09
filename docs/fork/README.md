# MuseScore Realtime — fork working notes

Private fork of **MuseScore Studio v4.7.8** focused on the things upstream deprioritises:
realtime MIDI capture, visual feedback while playing, and correctness of MIDI round-trips.

- Fork: `perotinus77/MuseScore-Realtime`
- Active branch: `midi-realtime-4.7` (tip `7d9fe03196`, upstream base merge `22c9d9977b`)
- Local clone: `/Volumes/pawel_data/DEV2026/musescore test files/MuseScore`
- Upstream: `musescore/MuseScore`, default branch `main`

## Charter

Build on the official release, never on a fork-of-a-fork. Every borrowed feature enters as an
isolated commit with provenance. Every commit must build and be testable on its own.

What we fix because upstream will not (yet):

1. **Realtime MIDI recording** — polyphonic capture, smart quantization, split point, triplets,
   latency compensation, velocity semantics, correct undo/redo.
2. **Live visual feedback** — played-note highlighting on the piano keyboard, and (next)
   highlighting driven by *incoming* MIDI while recording, not just by score playback.
3. **MIDI export fidelity** — unisons, grace notes, articulations, pedal, repeats/jumps, swing.
4. **Automation surface** — playback/transport control exposed to a local bridge (MCP/websocket).

Explicit non-goals for now: piano-roll editor (upstream says "later in 2027"), engraving-fork
features (ledger-line/beam controls), mobile/web ports, custom file formats. We do not invent a
`.msdz`-style suffix; scores stay `.mscz`.

## Documents

| File | Purpose |
|---|---|
| `STRATEGY.md` | the plan: unlock chains, sequencing, risks, what is still missing |
| `ROADMAP.md` | phases, current state, what is in flight |
| `HARVEST.md` | inventory of upstream PRs and third-party forks, with verdicts |
| `UPSTREAM-INTAKE.md` | rules for taking code from upstream/forks |
| `ARCHITECTURE.md` | hot files, dependency constraints, insertion points |
| `DEV.md` | build/run/test on this machine, known environment quirks |
| `LICENSING.md` | licence compatibility and attribution rules |

## Status snapshot (2026-12-09)

- `feat/piano-keyboard-playback` — upstream-bound keyboard highlight ported onto the fork,
  4 commits, 322+/8−, 9 files, full build green (`MuseScoreStudio`, 2710 steps).
- `harvest/upstream-4.7.8` — 12 upstream PRs being applied one commit each (see `HARVEST.md`).
- Live-input keyboard highlighting — design done, not implemented (see `ARCHITECTURE.md`).
- `docs/fork-guide` — this document set.
