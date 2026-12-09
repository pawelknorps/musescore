# Roadmap

Ordered by value per unit of risk. Each phase ships on its own branch, builds, and is manually
smoke-tested before the next starts.

## P0 — done

- Base moved to official **v4.7.8** (`22c9d9977b`), keeping the realtime recording work.
- Keyboard highlight port (`feat/piano-keyboard-playback`): `activeNotesAtTimestamp()` over
  `PlaybackModel::originEvents` + `ActiveNoteInfo` through `INotationPlayback`, consumed by
  `PianoKeyboardController`; per-instrument colour blending, note-name labels, hand-split colouring.
- Branch builds: `MuseScoreStudio`, 2710/2710 steps.

## P1 — in flight

0. **Assemble `fork/experimental` on the chosen base** — the single next action:
   - recorder from `perotinus77` (squash-import the `src/` delta, author metadata preserved;
     drop README/icon/CI/branding commits),
   - `harvest/upstream-4.7.8` minus the inert `#34030`,
   - `flappix` MCP transport patch (26 files, +517/−33, applies clean in this range).
   Resolve the single expected `notationmidiinput.cpp` clash once.
1. `harvest/upstream-4.7.8` — 10 upstream open PRs applied one commit each. Priority order and
   abort rules in `UPSTREAM-INTAKE.md`. Must-have: **#35968** (do not keep MIDI velocity on notes
   entered in real-time mode), **#34294** (pedal release gap), **#34796** (section-break pauses,
   based on the 4.7 branch).
2. **Live-input highlight** — light the piano keyboard from incoming MIDI while recording.
   Mechanism: `liveNotesChanged` channel on `INotationMidiInput` fed from `doProcessEvents` and
   `releasePlayingNotes`; `PianoKeyboardController` already subscribes to the notation layer.
   Constraint: preview `Note*` objects are transient and deleted on note-off — transport plain
   `{pitch, velocity, trackId}` values only.
3. **`seek` / `playbackPosition`** + live-note push over the bridge (missing from `flappix`).

## P2 — correctness harness

- Adopt the MIDI-export alignment harness from `pianomania-gg/composer`: fixture scores plus
  reference MIDI YAMLs (`testMidiPort`, `testVoltaDynamic`, `testMutedUnison`, quantization and
  `simplify_*`, `split_2_melodies`). This is the only public project we found that tests MIDI
  export against reference data.
- Add equivalent fixtures for realtime capture (split point, triplets, velocity, latency) so the
  fork's headline feature is regression-tested.

## P3 — playback control surface

Source: `flappix/MuseScore-mcp-fixes` @ v4.7.7, patch applies cleanly to 4.7.8, GPL-3.0, 26 files
+517/−33 (surface detailed in `HARVEST.md` §3).

- Port `play`, `stop`, `setLoop`/`loop-off`, `setPlaybackSpeed`, `setStaffMix`, `setMetronome`,
  `setVoicePlayback` — implemented as registered actions on `PlaybackController`, not QML hacks.
- Add what they lack: **`seek`/`playbackPosition`**, required for scrub, practice and any future
  roll. Upstream `#35769` (measure events in playback data) is the likely foundation.
- Compare against `~/Code/mcp-musescore` (73 notation tools, no transport at all) — the two sets are
  additive; do not re-port their notation tools.
- Optional extras from the same patch, separately: `newScore`, `transposeToKey`, `addGlissando`,
  `Score::checkConsistency`, `Selection::selectRange` fix.

## P4 — practice / score following (design only)

Extracted designs, not code: `cadenza` (advisory validator, asymmetric onset window, consumed
set), `pianobooster-ng` (`FollowYouTracker`, pause-on-miss / resume-on-chord, `tieBack()` exclusion),
`musescore-piano-practice` (`/target` polling contract). Implementable mostly in the bridge; only
pause/resume, MIDI-in and note colouring need native code.

## P5 — out-of-tree fast lane (after the four primitives exist)

No C++ required; each is days, not months:

- **AI edit-and-listen loop**: `mcp-musescore` (73 tools) + transport/seek → edit score, seek to bar,
  play, evaluate, refine.
- **External piano roll / MIDI editor** synced over the bridge — replaces the 6–12 month in-tree
  effort and has nothing to unwind when upstream ships its own.
- **Practice / follow-you mode** consuming the live note stream + `seek`/pause (designs in `HARVEST.md`).

## P6 — external piano roll (out-of-tree, after P5 primitives)

Two explicit cuts, ship in days not months:

- **Cut 1 (2–3 days, read-only):** note dump (`pitch, tick/ms, duration, staff/voice, hand`),
  playhead + scrub via `seek`, live MIDI overlay from `liveNotesChanged`. Zero undo risk.
- **Cut 2:** bidirectional editing (move/resize/velocity/add/delete) — requires stable element IDs
  and atomic undo-grouped mutations over the bridge. Never block Cut 1 on Cut 2.

## Watch list (no work)

- Piano roll: upstream 4.8 (Feb 2027) and 5.0 (H2 2027) do **not** include it; official position is
  "later in 2027", internal work not started as of Oct 2026. If it slips again, revisit.
- `#34351` (piano keyboard playback highlight, QA PASS 2026-07-28): if upstream merges it, drop our
  duplicate and rebase on theirs.
- `#22398` (highlight notes under playback cursor, draft): natural pairing with our keyboard work.
