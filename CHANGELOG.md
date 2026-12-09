# Changelog

User-visible changes in the fork, newest first. Dates are local build dates; entries
without a SHA are doc-only. Status words match `FORK-README.md` — nothing here is
claimed beyond what was exercised.

## 2026-12-09

### Bridge

- Add WebSocket bridge server (protocol v0) inside MuseScore: `hello`, `score`,
  `position`, `transport`, `seek`, `loop`, `speed`, `metronome.set`, `mixer.set`
  (`4f026b3622`, score writer `8bee950802`).
- Fix handshake: message callback is installed on connect, so the first `hello` frame
  is delivered (`a8f798fca5`).
- Add `liveNotesChanged` channel to `INotationMidiInput` for note-on/off values
  (`8c2e434739`).
- Verified bridge frames against a live app: hello, score, play/position, seek, stop,
  loop does not start playback, speed echoes re-derived loop ms. `metronome.set` and
  `mixer.set` sent without error frames; `liveNote` delivery and >50k-note chunking
  remain untested.

### Playback and recording

- Light piano keys from live MIDI input, not just written score notes (`fe67110f43`).
- Import realtime MIDI recorder from `perotinus77/MuseScore-Realtime@7d9fe03196`,
  GPL-3 with authors intact: polyphonic capture, quantization, de-swing, velocity
  preservation, smart dynamics/accents, drumkit split, hand split, overdub, CC64
  pass-through (`425146ec20`).
- Import perotinus77 follow-ups: cross-barline rests, auto-update prompt disabled
  (`354e631ae5`).
- Port `flappix` MCP transport actions onto `PlaybackController`
  (`b1d95702b1`).
- Add Ableton Link transport/tempo module and vendored Link 4.1.1
  (`2a32e554e1`, `9d413d1fa4`) — builds; two-instance sync **unverified**.

### Upstream ports

- Quickwins A (`85b7797de7`): `#35942` `#33096` `#35941` `#33890` — lyrics melisma on
  non-US layouts, fretboard placement through save, H/ti/dó/fá/lá chord spellings,
  down-arrow to empty lyric verses.
- Quickwins B (`19f0ef423c`): `#35867` `#35864` `#35821` — barline span local to score,
  tremolo dots from symbol bbox, buzz-roll centring.
- Quickwins C (`d2a35a7749`): `#35905` `#35869` `#35815` `#35887` — time-signature text
  through undo, barline restored on undo, transpose dialog key default, cursor position
  when tying in voices 2–4.
- Wave2-e (`f8f4bf5ef8`): `#35816` `#34492` `#26513` `#35709` `#24476` `#31154` `#35823`
  — configurable out-of-range colours, hidden hairpin end offsets, palettes panel
  re-creation, pedal/hairpin inside MM rests, empty systems dropped, multi-child
  dynamics import, sustain pedal survives part export.
- Import Al532 MIDI workflow: tie into rest, chord selection, courtesy accidentals,
  spelling (`4ea5efb52c`).
- Harvest set from `harvest/upstream-4.7.8`: `#35968` `#32189` `#34909` `#34294`
  `#34796` `#35873` `#34706` `#35952` `#35385` — realtime velocity reset, GM metronome
  pitches, pasted tempo marks, pedal release gap, section-break pauses, unison
  zero-length notes, compound articulations, grace notes in MIDI export, articulation
  channels. `#34030` ported then reverted as inert on 4.7.8.
- Piano keyboard highlight port: score-playback keys, note-name labels, hand-split
  colouring (`622a2304df`, `f902fef8be`, `19056b652e`).

Fourth intake wave was Al532/MuseScore-MIDI-Workflow, squashed as `4ea5efb52c` (tie
into rest, full-chord selection after input, per-note courtesy accidentals, MIDI pitch
spelling). wave2-e is the fifth intake wave.
