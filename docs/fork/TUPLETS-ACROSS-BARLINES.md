# Tuplets across barlines: state, workarounds, decision

Status checked 2026-12-11 against `v4.7.8` and upstream `main`.

## Nobody has fixed it

- **Upstream issue #19234** ("Tuplets across barlines") has been **open since 2023-08-30**,
  no milestone, no assignee. Duplicate #19993 was closed 2023-11-10 with cbjeukendrup's
  answer: "definitely something that is planned, but … data model is getting a significant
  overhaul, so it may still take a while."
- The model still enforces one measure in `src/engraving/editing/edit.cpp`:
  `// A tuplet must not cross a barline or the end of its parent tuplet`, with
  `tupletLimit()` returning `measure->endTick()`.
- In 4.7.8 the UI only creates a tuplet over the selected chord/rest
  (`NotationInteraction::addTupletToSelectedChordRests` → `Score::addTuplet(chordRest, …)`),
  so no range entry path exists.
- `main` gained **range tuplets** (`d4bd5bd56f`, 2026-10-01, #18980) — but the commit
  itself repeats "must not cross a barline". Not in 4.7.8.
- No 4.x fork implements it: `pianomania-gg/composer`, `perotinus77/MuseScore-Realtime`,
  `Al532/MuseScore-MIDI-Workflow` all carry upstream's limitation (perotinus verbatim).
- Our `harvest/upstream-4.7.8` contains no cross-barline tuplet work; the intake gate
  excludes notation/UI features anyway.

## What other apps do

- **Dorico**: first-class. Tuplets split at barlines by default, and a property draws one
  bracket across the barline ("Allow tuplets to span barlines", 6.2 help).
- **Sibelius**: not native; Avid's *Tuplet Over Barlines* plugin builds sub-tuplets that
  behave as one, with correct playback when Live Playback is on; generated durations are
  awkward to edit.

## Workarounds that actually work in 4.7.8

1. **Split and tie (recommended).** Write the first fragment as a tuplet that fills the
   rest of the bar, then a second tuplet in the next bar covering the remainder, tie the
   last note across, hide both brackets/numbers (Inspector → tuplet → "Number/Bracket:
   none"). Playback, MIDI export and the `8766` dump are tick-based, so they follow the
   written tuplets correctly.
2. **Join measures** (Tools → Measure → Join), enter one tuplet, then split — **fails**:
   splitting inside a tuplet is refused (`Segment::splitsTuplet`). Do not start here.
3. **Measure-properties hack**: double the measure's actual duration, add the tuplet,
   restore the barline from the palette, hide filler beats. Renders, but barline masking
   is broken upstream (#27542), so it looks wrong at system boundaries.

## Decision for this fork

Do not implement it now. Reasons, in order:

- The cheap version is not cheap: one bracket cannot live on two systems. `Tuplet`'s parent
  is a single `Measure`; `rtick()` subtracts `measure()->tick()`; `addMissingElements()`
  searches one measure; `SystemLayout::layoutTuplets()` lays out each top tuplet per
  system; `TupletLayout::layoutBracket()` assumes one `cr1…cr2` pair. A correct feature
  needs per-system bracket segments, like `BeamSegment`/spanner segments.
- Every adjacent subsystem assumes one measure: `Segment::splitsTuplet`,
  `splitjoinmeasure.cpp`, `range.cpp` copy/paste, MusicXML import
  (`new Tuplet(cr->measure())`).
- A "same-system only" prototype is ~2 weeks (drop `tupletLimit`, fix `rtick`,
  `addMissingElements`, split guards, tests) and knowingly breaks at system breaks and in
  bracket masking.
- Production quality is a **1–3 month layout change**, not a bug fix.

Revisit if upstream #19234 moves, or if a deliverable genuinely needs one bracket across a
system break. Until then, the split-and-tie recipe above is the documented answer.
