# Architecture notes

Only the parts this fork actually touches or plans to touch. Line references are to 4.7.8.

## Module dependency direction

`notationscene` → `notation` → `engraving`. Never the reverse. Consequence: the piano keyboard
lives in `notationscene` and can subscribe to notation-layer notifications; the notation/recording
layer cannot call into the keyboard.

## Hot files

| File | Why it matters |
|---|---|
| `src/engraving/playback/playbackmodel.{h,cpp}` | `activeNotesAtTimestamp()` (our port) + fork's realtime velocity branch (`userVelocity() >= 96`). Any upstream PR touching this file conflicts. |
| `src/notation/inotationplayback.h` | `ActiveNoteInfo { int pitch; uint64_t trackId; }` — the only data that crosses the layers for highlighting. |
| `src/notation/internal/notationplayback.{h,cpp}` | `collectPlaybackTracks()`, `activeNotesAtTimestamp()`; fork adds `notationChanged` notification. |
| `src/notation/internal/notationmidiinput.cpp` | Realtime record path; preview note creation; **insertion point for live highlighting**. |
| `src/notationscene/qml/MuseScore/NotationScene/pianokeyboard/*` | Controller owns subscriptions and `KeyState`; view paints and holds the instrument palette. |
| `src/importexport/midi/*` | MIDI export; the area most upstream PRs in the harvest touch. |

## How highlighting works today

```
PlaybackModel::originEvents  --(currentPlaybackPositionChanged, 5 s lookback)-->
  INotationPlayback::activeNotesAtTimestamp() --> PianoKeyboardController::updatePlayingKeys()
  --> KeyState::Played --> pianokeyboardview paints key + instrument colour
```

Consequences and limits:

- `originEvents` contains only **score-rendered** events. Notes still being captured from MIDI
  hardware are not in it, so recording does not light the keyboard.
- Preview notes created by the record path are transient `Note` objects, deleted at note-off.
  Never pass `Note*` across layers; transport plain values.
- The existing `midiInput()->notesReceived()` channel maps to `KeyState::Selected`, not `Played`;
  the controller already subscribes to it, so extending it is cheap but not free.

## Planned live-input path

```
NotationMidiInput::doProcessEvents()  (note-on, ~L259-274)
NotationMidiInput::releasePlayingNotes()  (note-off, ~L513)
        |
        v  new channel: liveNotesChanged(std::vector<LiveNote{int pitch; int velocity; uint64_t trackId;}>)
PianoKeyboardController  (already injects notation; extend its existing subscription)
        |
        v  merge into the Played key set with a short decay so fast passages remain visible
```

Data available at the source: `event.note()` (MIDI number), `event.velocity7()`, computed tick,
`m_recordingStaffIdx`/track, opcode. 20 ms drain cycle is the effective update rate.

## MIDI export

Export correctness is verified with fixture scores and reference MIDI from the composer fork
(`HARVEST.md`), not by ear. Any change to `src/importexport/midi/*` must run that harness before
merge.

## Known environment quirk

`build/ninja/CMakeCache.txt` was generated for `/Volumes/pawel_data/DEV2026/MuseScore`; after the
directory was moved, a symlink `DEV2026/MuseScore → DEV2026/musescore test files/MuseScore` keeps
the cache valid. Re-run cmake and drop the symlink when convenient.
