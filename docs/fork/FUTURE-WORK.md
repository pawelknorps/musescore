# Future work — eight capabilities the seams could carry

MuseScore 4 is a static document engraver: the score is edited, laid out, printed, and played back,
but it does not participate in the session around it. Below are the eight areas where that shows, each
mapped onto the seam we already have — 8766 (read + transport), 8765 (atomic edits via the plugin
channel), the Link clock, and MCP as the automation client. "Gap status" was grepped in this tree
(4.7.8), not assumed; third-party vendored noise is excluded.

## Gap map

| Area | What upstream lacks | How we close it on 8766 / 8765 / Link | C++ required? | First slice |
|---|---|---|---|---|
| **1. Film scoring** | **Verified absent** for the window and timeline. No video window; no SMPTE timeline (23.976–60 fps); no hit-points that stay on frames across tempo changes. `src/framework/media` holds an ffmpeg **encoder** (`ivideoencoder.h`) and `src/importexport/videoexport` only; `SMPTE` appears only as the MIDI-file division field (`midifile.cpp`) and in vendored fluidsynth/flac. | Browser `<video>` slaved to `transport.anchor` + Link beat clock; tempo-map calculator places bar lines on requested frames and writes the map through 8765. Export-side video already exists, so the missing half is the timeline, not the codec. | yes — the dump must carry `tempo_map` + `measures` (§ schema pass); frame↔tick maths is client-side | Read `score` with a real tempo map, plot frame markers in a canvas ruler |
| **2. Stage / rehearsal mode** | **Unverified** as a feature gap — no setlist or vamp code found, but a dedicated reader view was not searched for. No clean reader view on tablet/monitor; no setlist switching; no vamp or safety loops with MIDI/OSC exit. | `/stage` served by 8766 (SEAM-EXTENSIONS §5), foot-controller drives jump/loop-exit; every action is an existing `transport.*` frame. | no | Static `/stage` page with score image + next/prev that sends `transport.seek` |
| **3. Reference audio & transcription** | **Verified absent** (no audio lane, waveform or time-stretch; `waveform` appears only in vendored codecs and the WASAPI driver). No multitrack audio lane with waveform, stem mute, or pitch-preserving time-stretch. The engine (`src/framework/audio`) is playback-only. | WebAudio lane inside `/roll` synced to `transport.anchor`; or parallel stems in a Live session over Link + `LinkAudioSink` (`LINK-SYNC.md:195`). | no for the single-track lane; yes only if alignment needs dump-time data | Peak envelope from one decoded `AudioBuffer` on a canvas in `/roll`, cursor from the anchor |
| **4. Orchestration, condensation, range control** | **Partial.** No tessitura/timbre-aware explode, no condensing to a conductor stave, no range/leap warnings. `explodeSelectedStaff()` exists (`notationinteraction.cpp:6349`) but only splits chords/voices, and is not range-aware. `condens*` matches only vendored third-party files. | Score-graph analysis in Python/TS over 8766 (per-instrument range, doubling, voice crossing); results written back through 8765. | no, once dump carries per-note track/staff and instrument metadata | Range-violation report for a 4-stave brass section, read-only |
| **5. Microtonality & tunings** | **Partial.** No Scala `.scl`/`.kbm`, no harmonic-series tuning, no automatic mapping of microtonal accidentals onto MPE/multichannel pitch bend. No `.scl` anywhere in `share` or `src`; `scala` hits are `scalar` in audio SIMD. `Note::tuning()` (`note.h:210`, cent offset) and `accidentalType()` (`note.h:238`) exist; `PitchBend` exists as an MPE articulation (`mpe/events.h:264`) but nothing maps tuning to it in playback. | Tuning post-processor at the MIDI/VST3 event boundary: read cents + accidental, emit per-note bend or MPE channel. | small — one mapping pass in the playback/export boundary, not a new engine | Quarter-tone score → verify cents reach the sampler instead of collapsing to 0–127 |
| **6. Algorithmic composition & live coding** | **Verified absent** for OSC (`OSC` appears in no shipped source); no Euclidean, pitch-class or sonification tooling found. Dated isolated QML plugin API; no bidirectional OSC; no Euclidean generators, pitch-class-set transforms, data sonification. The only `OSC` strings in `src` are vendored opus `osce*` and `convertFileToScore` false hits. | MCP + atomic 8765 writes behind an OSC bridge (Python/Max), so generators live outside the binary. | no | Bridge that turns OSC `/muse/note` into one `replaceNotes` action |
| **7. String-instrument ergonomics** | **Partial.** No live fretboard visualisation (the guitar counterpart of the highlighted piano keyboard); no position/fingering solver that accounts for hand span and alternate tunings. `FretDiagram`/`FretBox` (`src/engraving/dom/fret.*`) render static chord boxes; `Fingering` is a text element (`dom/fingering.*`); `Note::string()` (`note.h:255`) and `Note::fret()` (`note.h:244`) are stored but unused for solving. | SVG fretboard in the 8766 client, fed by `liveNote` + `Instrument::stringData()` (`instrument.h:351`); solver writes tunings/fingerings via 8765. | small — `string_data` and per-note `string`/`fret` in the dump | Fretboard lights up from `liveNote` for one standard-tuned guitar |
| **8. Semantic versioning & variants** | **Partial.** `score_rev` is specified but unverified in code; no variant model exists. `.mscz` is a binary archive `git diff` cannot read; no way to hold alternative takes of an 8-bar passage in one project. | Snapshots of the canonical text repr keyed on `score_rev`, human-readable diffs of pitch/rhythm/dynamics, variant swap via 8765. | no | `score.get` → NDJSON snapshot, diff two revs of the same 8 bars |

## Where the architectural advantage actually is

DAWs and notation apps built almost every row above as a closed module inside a monolithic UI: video
player, audio lane, OSC server, condensing engine, fretboard view each ship as a subsystem of one
application and cannot be reused outside it. Here the core stays what it already is — an engraving
engine, a Link clock participant, and an audio host — and the eight areas become out-of-process
modules over two ports. That is the whole bet: the interesting features are not in the binary, so
they do not pay rebase tax (`STRATEGY.md`).

The counterargument is plain and partly true today. Out-of-process modules are only cheap if the dump
is semantically rich, and the current `score` payload carries notes only: `pitch`, `startTick`,
`durationTicks`, `voice`, `staff`, `trackId`, `hand`, `velocity` (`BRIDGE-PROTOCOL.md` §note shape).
No tempo map in the writer, no accidentals, no strings, no articulations. So items 1, 3, 4, 6 and 7
are not cheap until the dump is enriched, and that enrichment is C++ in tracked code, in the one file
we cannot avoid maintaining (`bridgescorewriter`). "Zero new C++" is true for the client work and
false for the data it needs.

## One schema pass, not five

The five debtors above are the same debt. One pass over `bridgescorewriter`, four structures, every
field already present in the DOM — nothing is invented, only serialised:

| Schema field | Source in dom (verified in this tree) | Unlocks |
|---|---|---|
| `tempo_map` + `measures` | `Score::tempomap()` (`score.h:793` → `dom/tempo.h:70`, `tick2time`/`time2tick` at 85–88) and `Score::sigmap()` (`score.h:794` → `dom/sig.h:139`) plus measure start ticks (`firstMeasure()`, `score.h:856`) | 1 and 3 |
| `accidental_type` + `tuning` | `Note::accidentalType()` (`note.h:238`), `Note::tuning()` (`note.h:210`, cent offset) | 5 |
| `string_data` + per-note `string`/`fret` | `Instrument::stringData()` (`instrument.h:351`), `Note::string()` (`note.h:255`), `Note::fret()` (`note.h:244`) | 7 |
| Expressive spans and tags | `PlaybackContext` (`playback/playbackcontext.h`): `dynamicLevelLayers`, `textArticulations`, `soundPresets`, `playingTechnique`, hairpin spans | 4, and the Phase 4 VST shaper |

Rationale per row, because each one is a correctness argument, not a convenience:

- A scalar BPM cannot map ticks to SMPTE frames, and cannot align a waveform across rit./accel. and
  meter changes. Frame-accurate markers and audio alignment both need the piecewise map.
- MIDI pitch 0–127 flattens quarter-tones. The cent offset exists per note; without it in the dump no
  client can render or export a tuning.
- Pitch alone is ambiguous on a string instrument: the same sounding pitch is several string/fret
  combinations, and the choice depends on `StringData`. Without it a solver has no open strings and a
  fretboard view has no geometry.
- Dynamics, articulations, hairpins and play-technique annotations are already resolved into
  `PlaybackContext`; shipping them costs a serialiser, not a resolver.

This is **one** C++ pass with a bounded rebase surface: additive fields in one new file
(`bridgescorewriter.{h,cpp}`), no edits to hot files. Adding a field later means a second pass on the
same file plus a second round of client changes — exactly the cost we are avoiding by doing the four
together. The protocol draft already reserves `tempoMap` and `measures` in the `score` envelope; the
pass makes them real and adds the rest.

Falsification note on item 3: it stays high priority and stays cheap **as long as** it is one
reference track rendered as a min/max peak envelope from a WebAudio `AudioBuffer` onto a 2D canvas —
roughly 60–80 lines, no dependencies, driven by the same anchor extrapolation as the playhead. Demote
it below item 6 only on scope creep — multi-stem mixing, non-destructive warping, or pitch-preserving
time-stretch. All three exist already in Live over Link + `LinkAudioSink`; rebuilding them in the
browser is the definition of the mistake this architecture is meant to prevent.

## First three after Pass B

Ordered by value per unit of risk, assuming the schema pass has landed.

1. **Reference-audio lane in `/roll`.** Slice: one file, decoded, peak-envelope canvas under the note
   grid, cursor from `transport.anchor`, offset slider stored client-side. Falsifier: if the roll
   cannot hold a waveform without a rewrite of its layout/scene model, drop it below the OSC bridge —
   a lane that forces a roll rewrite is not the cheap slice described above.
2. **OSC bridge over 8766/8765.** Slice: Python process that maps a small address space (`/muse/play`,
   `/muse/stop`, `/muse/seek`, `/muse/note`) onto the bridge and the plugin channel; no new C++.
   Falsifier: if the 8765 write path cannot be driven at loop rate without stalling the UI, the bridge
   degrades to one-shot writes only and live-coding moves behind item 2 (stage view).
3. **`/stage` view.** Slice: read-only page served by 8766, score pages as images, next/prev sending
   `transport.seek`, a WebMIDI listener for a two-button foot pedal. Falsifier: if the score dump
   cannot supply page/measure geometry cheaply, the view falls back to system-break boundaries, and if
   even that is not reliable, defer until the dump carries layout.
