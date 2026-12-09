# MuseScore Experimental Fork (fork/experimental)

Unofficial, experimental **GPL-3** fork of **MuseScore Studio 4.7.8**. Not affiliated
with Muse Group or the MuseScore project. No warranty. Scores stay `.mscz`; the file
format is unchanged.

Repo: `pawelknorps/musescore`, branch `fork/experimental`. Upstream:
`musescore/MuseScore` (v4.7.8 tag `f40e07642`).

## What it does

Status is stated per item. "Tested" means exercised on a built binary on this machine;
everything else is unverified.

### Realtime MIDI recording — imported, builds

Recorder imported from `perotinus77/MuseScore-Realtime` (GPL-3, authors kept):

- Polyphonic capture onto the active staff; `Shift+R` record with one-bar count-in.
- Post-recording quantization (1/4–1/32, optional triplets), remembered between takes.
- De-swing: swung input timing written as straight notation; score swing still plays back.
- Optional MIDI velocity preservation (1–127) on created notes.
- Optional smart dynamics (`p`/`mf`/`f`) and accents (`>`) derived from velocity.
- Drumkit split: cymbals/hi-hats in voice 1, kick/snare/toms in voice 2.
- Grand-staff hand split (off, or C3–C5 split point); Auto / Chords-only / Overdub voice 2–3.
- CC64 sustain-pedal events pass through the MIDI input mapping.
- Regroup rhythms and single-step undo for a take.

### Live keyboard highlight — tested

Piano keyboard lights from incoming MIDI note-on/off while recording, not only from
written score events. Driven by `liveNotesChanged` on `INotationMidiInput`. Score
playback highlighting (per-instrument colours, note names, hand split) also present.
Not tested with physical MIDI hardware on this machine; frames were verified in code
and the channel is wired.

### WebSocket bridge — protocol v0, frames tested

One server inside MuseScore, `ws://127.0.0.1:8766`, token in `hello`. Verified live:
`hello`, `score`, `position`, `transport`, `seek`, `loop`, `speed`. Sent without error
frames but not deeply verified: `metronome.set`, `mixer.set`. Not verified: `liveNote`
delivery (needs real MIDI input) and chunked dumps above 50k notes.

Messages: `hello`, `score`, `position`, `transport`, `transport.play/stop/seek/loop/speed`,
`mixer.set`, `metronome.set`. Full contract in `docs/fork/BRIDGE-PROTOCOL.md`.

### Ableton Link transport sync — in progress, unverified

Vendored `Ableton/link` 4.1.1 (GPL-2.0-or-later) plus a transport/tempo module on branch
`fork/link`. Builds. Two-instance sync has **not** been tested; do not report it as
working. Policy: tempo and play/stop follow, 50 ms phase tolerance, local transport leads.

### Upstream PR ports — 27 applied

Nine harvest PRs from `harvest/upstream-4.7.8` (one was reverted as inert), eleven
quickwins PRs, seven wave2-e PRs. Details in `CHANGELOG.md` and `docs/fork/HARVEST.md`.

## Build

macOS, Homebrew Qt **6.11.1**, CMake + Ninja, Release. Target is **`MuseScoreStudio`**
(`MuseScore` does not exist; `mscore` is a phony alias).

```bash
cmake -S . -B build/ninja -DMUSE_MODULE_NETWORK_WEBSOCKET=ON
cmake --build build/ninja --target MuseScoreStudio
```

The WebSocket module is **OFF by default**; without the `-D` flag the bridge compiles out.
`CMakePresets.json` ships `ninja-base`, `clang-base`, `Qt-Clang-Debug`, `msvc-base`,
`Qt-Msvc-Debug` and `x64-*` presets; the command above is the tested path.

Binary: `build/ninja/src/app/mscore.app/Contents/MacOS/mscore`.
Run: `open build/ninja/src/app/mscore.app`.

Platform caveats:

- **macOS**: unsigned/ad-hoc builds are blocked by Gatekeeper; Link needs the local-network
  permission. Muse Sounds require the external MuseSampler install.
- **Windows**: Defender prompts for inbound UDP on first Link start; allow or Link sees
  0 peers. CI packaging bundles Qt6WebSockets.dll.
- **Linux**: Muse Sounds Pro is hidden upstream; GM playback uses the in-tree SoundFonts.
- A clean build is long; incremental rebuild after a source change is minutes.

Smoke test: open a piano score, Play (keys light), record a take with a MIDI keyboard,
export MIDI and compare, undo/redo the take.

## Ecosystem (out of tree, separate repos)

**`musescore-pianoroll`** — standalone browser piano roll (Vite + TypeScript, plain canvas),
read-only Cut 1.5. Connects directly to the bridge; `?mock=1` runs without MuseScore.
No editor writes yet.

**`mcp-musescore`** — MCP server exposing 87 tools: notation editing, score reading,
repeats, drum charts, export, plus transport/mixer tools over the same bridge protocol.
Clients of the bridge, never a second server.

**`musescore-regression-harness`** — headless MIDI-export regression checks. Exports
fixtures with `-f -o out.mid`, parses them with `mido`, diffs against per-case expected
events; non-zero exit on failure. No source tree touched.

## Attribution

| Source | Contribution | Licence |
|---|---|---|
| `perotinus77/MuseScore-Realtime` | realtime MIDI recorder (`midirecorder.{cpp,h}`) | GPL-3.0 |
| Alcibiade Minel / `Al532` | MIDI workflow import: tie into rest, chord selection, courtesy accidentals, spelling | GPL-3.0 |
| `flappix/MuseScore-mcp-fixes` | transport/mixer actions registered on `PlaybackController` | GPL-3.0 |
| musescore/MuseScore PRs | 27 ported PRs: `#35968 #32189 #34909 #34294 #34796 #35873 #34706 #35952 #35385 #35942 #33096 #35941 #33890 #35867 #35864 #35821 #35905 #35869 #35815 #35887 #35816 #34492 #26513 #35709 #24476 #31154 #35823` | GPL-3.0 |
| `g200kg/webaudio-pianoroll`, `ryohey/signal`, `PaulJoshi/OpenKeys` | reference/source for the out-of-tree piano roll and practice matching (not vendored here) | Apache-2.0 / MIT |

Upstream copyright headers are kept on imported files. Each borrowed change carries
`Source:` / `Upstream-PR:` trailers.

## Licence

GPL-3.0-only, same as MuseScore Studio. Imported GPL-2.0-or-later code (Ableton Link) is
compatible with GPL-3.0-only. No proprietary assets from the perotinus77 fork branding
(icons, CI, README) were imported; only `src/` code.
