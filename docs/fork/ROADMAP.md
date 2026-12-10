# Roadmap

Ordered by value per unit of risk. Each phase ships on its own branch, builds, and is manually
smoke-tested before the next starts. Strategy and rationale: `STRATEGY.md`.

## Done

- Base moved to official **v4.7.8** (`22c9d9977b`), keeping the realtime recording work.
- Keyboard highlight port (`feat/piano-keyboard-playback`): `activeNotesAtTimestamp()` over
  `PlaybackModel::originEvents` + `ActiveNoteInfo` through `INotationPlayback`, consumed by
  `PianoKeyboardController`; per-instrument colour, note names, hand-split colouring.
- Recorder, `flappix` transport, and upstream harvest applied as a replayable patch stack; full
  build green (`MuseScoreStudio`, 2710 steps).

## 2a — harden writes before adding features

No new tools land until all three hold:

- a rejected plugin write rolls back cleanly in the piano-roll UI;
- per-gesture undo maps 1:1 onto MuseScore's undo stack;
- `replaceNotes`' single-velocity-per-chord limit is fixed, or blocked in the UI with a clear message.

## 2b — close unverified edges in one pass

- Physical MIDI test for `liveNote` latency and keyboard feedback.
- Chunked score dumps stress-tested on large orchestral and big-band scores.
- Ableton Link wired into the practice metronome.

## 2c — prune the MCP surface

- Group 87 tools into ~15–20 high-leverage composites; make that the default profile.
- Demote primitives to an `advanced` namespace.

## 3 — signed binaries

- Notarised macOS builds plus Windows/Linux packages.
- macOS release procedure: [`RELEASE-MACOS.md`](RELEASE-MACOS.md).
- Auto-update, opt-in.
- Issue tracker with an explicit known-limitations list.

This phase is the gate to external users.

## 4 — fork-only differentiators last

Only after the capture→edit loop is signed and stable:

- Dual export (notation + performance MIDI).
- Link Audio.
- Score-following.
- VST3 expression (articulation keyswitches, CC dynamics) — decision record:
  [`EXPRESSION-MAPS.md`](EXPRESSION-MAPS.md); parked behind Link Audio verification, Pass A/B and the
  first signed build.
- Beyond that: the eight future capabilities (film scoring, stage view, reference audio, orchestration,
  microtonality, OSC/live coding, fretboard, variants) and the single dump-schema pass that unlocks
  five of them — [`FUTURE-WORK.md`](FUTURE-WORK.md).

## Watch list (no work)

- `#34351` (piano keyboard playback highlight, QA PASS 2026-07-28): if upstream merges it, drop our
  duplicate and rebase on theirs.
- `#22398` (highlight notes under playback cursor, draft): natural pairing with our keyboard work.
- Upstream 4.8 (Feb 2027) is the next base-switch candidate; revisit only when it is tagged and the
  patch-stack replay meets the switch rule.
