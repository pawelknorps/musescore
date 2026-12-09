# VST3 expression support — decision record

Status: decided 2026-12-09, not implemented. Scope: third-party VST3 instruments responding to
articulation keyswitches and continuous dynamics. Nothing here concerns internal synths (`mscore_*`)
or SoundFonts.

## Decision: in-tree, Path A

Expression mapping lives in `VstSequencer`, not in an out-of-process shaper fed by the 8766 bridge.

A shaper was the cheaper-looking option until the bridge dump was measured: 8766 emits notes only. A
shaper would therefore need the same `bridgescorewriter` export work *plus* a reimplementation of
articulation→keyswitch resolution outside the engraver, duplicating rules that MPE already computes.
MPE already delivers `TextArticulationEvent`, `SoundPresetChangeEvent`,
`NoteEvent::expressionCtx().articulations` and `DynamicLevelLayers` to `VstSequencer`'s doorstep;
`vstsequencer.cpp:104-108` drops all of them. Consuming what is already there is the smaller diff.

Constraint: the implementation stays small and upstreamable. Upstream #34385 ("send articulation
keyswitches to VSTs") has been open since 2026-07 with no design, so there is a plausible landing
target.

## Verified current state

- `src/engraving/playback` produces **no** `ControllerChangeEvent` at all. Dynamics reach a VST as
  gain automation: `setVolumeGain` in `src/framework/vst/internal/synth/vstsynthesiser.cpp:255`,
  fed by `VstSequencer::addDynamicEvents` (`vstsequencer.cpp:116-123`).
- `VstSequencer` consumes only `Modulation`, `SustainPedalOnOff` and `PitchBend`
  (`vstsequencer.cpp:178-194`); every other `ControllerChangeEvent` type is dropped.
  `SUPPORTED_CONTROLLERS` (`vstsynthesiser.cpp:32-38`) already contains `kCtrlExpression` (CC11), but
  it never resolves, because `mpe::ControllerChangeEvent` has no `Expression` type and nothing
  renders one. CC11 is therefore dead configuration, not a working path.
- `SoundPresetChangeEvent` and `TextArticulationEvent` are dropped outright
  (`vstsequencer.cpp:104-108`).
- Keyswitch ordering is a documented hack: `sortNoteOnEventsByPitch` sorts note-ons by pitch —
  "Hack to make keyswitches work until we have proper UI support"
  (`vstsequencer.cpp:295-323`, issue #32150). Upstream accepted "put the keyswitch staff above" as a
  workaround rather than fixing event order.
- Slurs collapse to `ArticulationType::Legato`
  (`src/engraving/playback/metaparsers/internal/spannersmetaparser.cpp:75-78`); no note-off overlap
  is produced.
- There is no expression-map file format. `share/instruments/instruments.xml` holds instrument
  descriptors only.

## Slices

1. **Keyswitch consumer — 2–3 days.** Small JSON map keyed by `soundId`; consume
   `SoundPresetChangeEvent`, `TextArticulationEvent` and `expressionCtx().articulations` in
   `addPlaybackEvents`; 10–15 ms pre-roll before the note it marks. Accept: a test score with
   `pizz.`, `arco` and `staccato` shows, in a MIDI monitor, each keyswitch arriving before its
   note-on.
2. **Dynamic CC renderer — 3–5 days.** Emit `ControllerChangeEvent` from `DynamicLevelLayers` (CC1 and
   CC11); add the missing `Expression` event type and map it to `kCtrlExpression`; bypass
   `addDynamicEvents` whenever MIDI dynamic routing is active. Accept: a hairpin produces a monotonic
   CC ramp, and `pp`/`ff` are not attenuated twice.
3. **Legato and length rules — 2–3 days.** Duration thresholds selecting short vs sustained patches,
   plus 15–30 ms note-off overlap when `Legato` is present. Accept: a slurred pair overlaps by exactly
   the configured amount in a MIDI capture.

## Requirements (not advice)

1. **Bar-1 negative pre-roll.** At tick 0 there is no room before the note. Clamp the keyswitch to 0
   and shift the note-on by +15 ms. Mid-score use a 5 ms pulse (on at −15 ms, off at −10 ms) rather
   than a held switch, so VST active-note tables do not accumulate stuck keys.
2. **Sticky vs per-note.** `SoundPresetChangeEvent` and `TextArticulationEvent` are sticky states;
   note articulations are per-note. Cache `activeBaseSwitch` and emit the revert keyswitch before the
   next unmarked note.
3. **Double attenuation.** Never run `setVolumeGain` dynamics and CC11 dynamics at once on the same
   instrument. The routing choice is exclusive per instrument and must be asserted, not assumed.

## Map format

The smallest format that loads real data: a JSON subset of Cubase/Dorico `.expressionmap` semantics —
slot trigger → keyswitch note / CC / program change, a note-length condition, and channel. A
`.expressionmap` XML importer is added later, and only if users ask.

No promise of full Cubase compatibility: their format changed in Cubase 15 and is reverse-engineered.

## Sequencing

Parked behind, in order: Link Audio verification, the Pass A merge (`c28d50d595`, `d3dba672e0`,
`a4a74ac7ce`), Pass B (`/roll` static route plus `t_driver` plumbing in tracked
`src/framework/midi`, normalising `tick_t` to `steady_clock` µs at the platform boundary), and the
first signed macOS build. Phase 4 ordering in [`ROADMAP.md`](ROADMAP.md) applies: ship the
capture→edit loop first.

## UACC (CC32) as the first target

External documentation, unverified in this repo: three Spitfire Kontakt libraries (Symphony Orchestra,
Bernard Herrmann Composer Toolkit, Hans Zimmer Percussion Professional) implement **UACC v2** on **CC32**.

1. **Why it simplifies Slice 1.** One articulation → CC32 map covers the template: no keyswitch note
   table, no low-bass/percussion pitch collision (`sortNoteOnEventsByPitch`), no pulse tracking.
2. **Artikulacja → CC32.** *Spitfire's published UACC numbering, not verified against the libraries
   in this repo:*

   | articulation | CC32 |
   |---|---|
   | ord./arco | 1 |
   | legato | 20 |
   | spiccato/staccatissimo | 42 |
   | staccato | 44 |
   | tenuto | 50 |
   | marcato | 52 |
   | pizz. | 56 |
   | col legno | 58 |
   | tremolo/flutter | 11 |
   | con sord. | 7 |
   | sul pont. | 18 |

   Spitfire's "UACC Keyswitch" mode instead fires one C-2 keyswitch whose velocity equals the UACC
   code; used for stacked/multi-patch instruments.
3. **Implementation gap.** CC32 is **not** in `SUPPORTED_CONTROLLERS`, so `paramsMapping()` gives it no
   VST parameter ID. Either (a) add bank-select to `SUPPORTED_CONTROLLERS` and
   `mpe::ControllerChangeEvent`, or (b) emit a raw MIDI CC `VstEvent` bypassing parameter-ID mapping.
   Decide at Slice 1 whether Kontakt accepts a raw CC32 `VstEvent` without a mapping. (b) is
   preferable if it works: it avoids touching the shared controller enum for a library-specific need.
4. **Dynamics routing per patch class.** Sustained/legato patches (UACC 1–34) take
   `DynamicLevelLayers` on **CC1**, CC11 held as an expression ceiling (~110–127) and
   `setVolumeGain` bypassed; short and percussion patches take dynamics on **note velocity**, because
   those libraries select layers by velocity.
5. **Operational notes (16 GB machine).** Multi-instrument `.nkm` multis: 16 slots over MIDI channels
   1–16, articulation lock UACC.
   Kontakt purge-then-play to cut RAM.
   Heavy templates: host Kontakt in Live/Element via Link + virtual MIDI, MuseScore mixer muted.
