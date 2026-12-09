# Harvest inventory

Everything we intentionally borrowed, and everything we evaluated and rejected. Verified data,
date-checked **2026-12-09**. Numbers are `files / ±lines`.

## 1. Upstream PRs (musescore/MuseScore, 224 open at audit)

Intake branch `harvest/upstream-4.7.8`, one commit per PR, trailer `Upstream-PR: <url>`.

### Tier A — applied (or attempted), small and isolated

| PR | Size | Content | Why |
|---|---|---|---|
| #35968 | 1f 12+/2− | don't keep MIDI velocity on notes entered in real-time mode | direct hit on our recording path |
| #32189 | 1f 4± | GM metronome pitches | trivial, playback fidelity |
| #34030 | 2f 27± | microtonal key signature playback | playback correctness |
| #28148 | 3f 30± | kCtrlVolume events to VST instruments | MIDI/VST control |
| #34909 | 3f 61± | pasted metronome markings update tempo | editing→playback consistency |
| #34294 | 12f 94± | configurable pedal release gap (VST + MIDI) | pedal semantics matter for MIDI-in |
| #34796 | 5f 134± | section-break pauses with repeats/jumps (base **4.7**) | cleanest pick, export fidelity |
| #35873 | 5f 147± | zero-length notes when exporting simultaneous unisons | export fidelity |
| #34706 | 3f 132± | accent/marcato compound articulations in MIDI export | export fidelity |
| #35952 | 8f 161± | missing grace notes in MIDI export | export fidelity |
| #35385 | 8f 146± | articulation channel metadata across save/reopen | export fidelity |
| #35736 | 9f 252± | dynamics on voltas and jumps | playback correctness |

### Tier A — port log (`harvest/upstream-4.7.8`, 2026-12-09)

**10 of 12 applied**, one commit each, build green (50 files, +968/−172 on top of the keyboard port).

| PR | Result | Detail |
|---|---|---|
| #35968 | applied | 8-line conflict with the fork's `flushSound` realtime branch; both paths kept |
| #32189 | applied | clean |
| #34030 | applied but **inert** | only `Note::effectiveCentOffset()` lands; nothing consumes it in 4.7.8. Drop unless we wire the playback side |
| #34909 | applied | 1-line header conflict |
| #34294 | applied | clean; touches `notationplayback.cpp` with a 4-line config listener |
| #34796 | applied | clean |
| #35873 | applied | clean; rewrites note-off handling in `compat/midi/event.cpp` — smoke-test unison export |
| #34706 | applied | clean |
| #35952 | applied | head was a merge commit; squashed its 3 real commits, kept fork eids |
| #35385 | applied | `read500/tread.cpp` is 5.x-only → dropped that path; write/read400/410/460 applied |
| #28148 | **skipped** | depends on upstream's `VstSequencer::addNoteEvent`/`addControlChangeEvent` refactor, absent in 4.7.8 |
| #35736 | **skipped** | depends on `scoreautomationcontroller.*` and the `DummyParentOr`/ownership-parent API (5.x-only) |

Verified corrections to the porting report:

- #35968 does **not** break the fork's recorded accents. The reset is gated by `isNoteInput`, which is
  false while recording, and `midirecorder.cpp` stores velocity from its own captured events
  (`ch.velocities`), not from preview notes.
- #34030 adds dead code in 4.7.8 — candidate for removal under the no-dead-patch rule.

### Tier B — deliberately deferred

| PR | Size | Reason |
|---|---|---|
| #34351 | 24f 2057± | superseded by our own port; QA PASS 2026-07-28, still open upstream |
| #22398 | 3f 96± | draft; highlights notes under the playback cursor — pair with our keyboard work later |
| #35769 | 4f 153± | measure events in playback data; touches `playbackmodel.cpp` where our patch lives |
| #35098 | 14f 701± | mixer API for the plugin system; large, but relevant to the MCP bridge |
| #35561 | 33f 1789± | playhead stays visible; big, user-visible win for practice later |

### Tier C — rejected

The remaining ~160 open PRs: instrument definitions, MusicXML/MEI import, braille, translations,
Layout-panel and mobile work. Nothing applies to a realtime-MIDI fork.

Note on states: upstream `blocked` = their CLA/review bot, irrelevant to us; `dirty` = conflicts
with *their* main, which does not imply conflict with 4.7.8.

## 2. Third-party forks

| Source | Base | Licence | Verdict |
|---|---|---|---|
| `pianomania-gg/composer` | **v4.7.4** (`UPSTREAM_BASE`), 1064 files +210k/−10k, full fork **not** a GitHub fork | GPL-3.0-only | Harvest the **test harness as a spec** (52 QTests + fixtures + gating target); the export engine is entangled with new DOM props and a rewritten layout — do not port. Details in §3a. |
| `flappix/MuseScore-mcp-fixes` (`mcp`) | **v4.7.7**, 26 files +517/−33, single squashed commit `85942d9` | GPL-3.0 | Only source that is genuinely cherry-pickable, and **v4.7.8-clean** (4.7.8 touches none of its files). Harvest the transport/mixer surface — details below. |
| `Celeste-fr/MS3-MS4playback-SSO` | MS 3.7 | **GPLv2 → incompatible with our GPLv3** | Ideas only, no code. Branches: `onset-model` (measured per-patch attack onset + transition glide, reduced by bootstrap rules), `reattack-split` (distinguish physical re-attack from too-short bow), `live-audio-guard` (chunk oversized ASIO blocks, sanitize non-finite samples, per-play health line). Only `live-audio-guard` maps cleanly onto 4.7. |
| `caribeedu/cadenza` | MS4 QML plugin + Tauri | MIT | Design reference: per-note `{pitch, offset_ql, duration_ql, track, staff}`, asymmetric onset window `[-0.82·tol, +1.38·tol]` (tol≈130 ms), consumed-note set, `POST http://127.0.0.1:8765/score`, free-running transport (advisory validation, never stalls). |
| `tthaishanlu99/musescore-piano-practice` | plugin + Python | unverified | Steal the polling contract (`/target {groupIndex, remaining, detected, finished}`), not the model — it drops ties and voices and stalls forever on unmatched notes. |
| `Martchus/pianobooster-ng` | hosts MuseScore as submodule | unverified | Native blueprint for `FollowYouTracker`: pause playback on miss, resume on chord complete, `tieBack()` exclusion, per-hand matching. |
| `llmmgit/MuseScore-ESP32-Piano-LED` | external | — | Idea only: full-state UDP LED frames with velocity→brightness. Cheap bridge add-on. |
| `Nytsai1029/MuseScore-EngraveImproved` | **4.6.5**, pre-notationscene layout | GPLv3 | Rejected: engraving-only, custom `.msdz` format, 358 commits, no piano/playback work. Not worth a rebase. |

## 3. flappix MCP playback patch — exact surface

Not a QML hack: every endpoint is a Q_INVOKABLE that dispatches a registered action into
`PlaybackController` / `NotationPlayback` / `audioSettings`.

| QML command | C++ landing point |
|---|---|
| `play` / `stop` | `playbackcontroller.cpp:65,128` (`play-start`), existing `stop` action |
| `setLoop` / `loop-off` | `loop-selection` (:63,126), `loop-off` (:64,127) → `loopSelection()` :1034, `disableLoop()` :1098, `currentPlayer()->setLoop` :1063 |
| `setPlaybackSpeed` | `playback-set-tempo-multiplier` (:66,134) → `setTempoMultiplier()` :1724 |
| `setStaffMix` / `setMetronome` | `playback-set-instrument-mix` (:67,139) → `setInstrumentMix()` :981 (audioSettings + `playback()->setOutputParams`) |
| `setVoicePlayback` | staff property `playbackVoiceN` + `playback-reload-cache`; enforced at `playbackmodel.cpp:565` |
| `newScore` | `qmlpluginapi.h:543` / `.cpp:398` → `file-new-with-options` (`projectactionscontroller.cpp:68,725`) |

Extras: `Cursor::moveToTick`, `Note::addGlissando`, `EngravingItem::harmonyName`,
`Score::checkConsistency`, `Score::transposeToKey`, `Selection::selectRange` fix.

Gaps: **no `seek` and no `playbackPosition` endpoint** — transport is play/stop only. Anything
position-aware (scrub, practice, future piano roll) needs one added.

Port risk: low. `notationplayback.cpp` untouched; only an 8-line hunk in `playbackmodel.cpp:~565`
overlaps our recording work. Real mass is `playbackcontroller.{h,cpp}` (93 lines) and
`selection.cpp`/`cursor.cpp` *if* the recording fork touched them — verify before picking.
`qmlpluginapi.*` and `projectactionscontroller.*` are additive; `createScore`, transpose,
glissando, plugin-restart and localhost binding are independently droppable.

Overlap with our `~/Code/mcp-musescore`: 73 tools, all notation-side, **zero** transport, mixer,
metronome, loop or speed. So this patch is additive, not a duplicate. Cite: repo at
`/Volumes/pawel_data/DEV2026/harvest/mcp`, plugin half at `/Volumes/pawel_data/DEV2026/harvest/ext`
(81 tools, MIT, shared ghchen99 lineage; the 1:1 overlapping notation tools need no port).

## 3a. pianomania composer — what is actually portable

Earlier assumption corrected: their tests do **not** compare against YAML reference dumps. They
assert MIDI events in code (note on/off ticks, velocities, pedal, trills, grace notes) — 52 QTests
in `src/importexport/midi/tests/midiexport_timing_tests.cpp`, harness in `testbase.{cpp,h}`, target
`iex_midi_pianomania_tests` gated on `Totals: 52 passed, 0 failed`
(`src/importexport/midi/tests/CMakeLists.txt:35-86`).

| Item | Size | Verdict |
|---|---|---|
| harness: `midiexport_timing_tests.cpp`, `testbase.*`, CMake gating | ~2,600 lines | **Harvest as spec**, then rebuild against 4.7.8 expectations |
| fixtures: `midiexport_data/` (38 new `.mscx`, 4,603 lines) | 38 files | **Harvest**; only 2 use a fork-only tag |
| export engine: `src/engraving/compat/midi/*` (velocity model 2,409 lines, render, pitchwheel) | +4,290 | Reject — depends on new `PianomaniaHeldNote`, `PyroSpan`, `RubatoZone` DOM props |
| `src/engraving/pm/*` + `systemlayout.cpp` rewrite | +3,725 / +6,871 | Reject — piano auto-layout, not our problem |
| MEI geometry exporter | +24,227 | Reject |
| package export (`pianomaniaexport.*`, game bridge) | +2,571 | Reject — game-authoring contract |
| piano trimming (templates, welcome/cloud removal) | small | Optional; low value for us |
| `docs/pianomania-upstream-reference-tests.md`, `...-fork-provenance.md` | 175 lines | **Read** — explains why their upstream suites are red and what they ignore |

Trap: the fork's engine rewrites MIDI export and the tests encode *its* ticks, so the suite passes
only against that engine. Copy the **pattern** (in-code event assertions + gated fixture suite),
not the expectations.

## 4. Upstream facts that shape the plan

- No piano roll in any 4.x release. Community PRE PRs `#9109`/`#20852` closed unmerged;
  `#9109` closed 2026-04-16 with "the piano roll will need to be developed internally".
- 4.8 (Feb 2027): shared staves, dynamics/tempo automation, offsets, page locks — no piano roll.
- 5.0 (H2 2027): web/mobile, AI — no piano roll. "Later in 2027" is the first mention.
- `#14428` (keyboard shows played notes) is P2, open since 2022; upstream declined the 2024 design
  for performance/architecture reasons, then never scheduled the replacement.

## 6. Reusable sources (evaluated 2026-12-09)

Per need, the least-work pick. All licences verified compatible (MIT/Apache-2/GPL-3).

| Need | Take this | Why | Cost |
|---|---|---|---|
| Piano roll (editable) | `g200kg/webaudio-pianoroll` (Apache-2.0, one 45 KB file, web component) | drag/edit/zoom/play cursor + a `notes` array we refill from the WS; no velocity rendering | low–med |
| Piano roll (GPU velocity shading) | `ryohey/signal` — `TickTransform.ts`, `NoteRectangles.tsx`, `NoteShader.ts` | velocity packed into a buffer; monorepo-internal packages (`@signal-app/pianoroll-editor`) are **not on npm**, so vendor | high |
| Velocity lane | `signal/packages/velocity-editor/src/createVelocityEditor.ts` | standalone factory | med |
| Practice / follow matching | `PaulJoshi/OpenKeys` (MIT, TS): `core/follow/{wait,playalong,followme}.ts`, `core/judge/{match,windows,scoring}.ts`, `core/score/events.ts` (`buildMoments` chord grouping) | plain TS, no DOM, synthetic-event tests; chord windows, held keys, tempo-scaled tolerance | low |
| Practice (baseline) | `CPJKU/score_following_game` (MIT, Python) | optimal-agent reference only | high |
| MIDI export diff | `ryohey/MIDI-Diff` `src/midi/{toAbsolute,noteAssembler,changes}.ts` + `mido` for CI | tick-accurate event diff → added/deleted/moved/modified | low–med |
| MIDI diff (alt) | `JX-Shen/Battuta` `src/diff.rs` (MIT, Rust) | per-tick event multiset, PPQ guard, duration tolerance | med |
| Bridge envelope/auth | Home Assistant `components/websocket_api/{auth,connection,commands}` (Apache-2.0) | `auth_required → auth → auth_ok`, monotonic `id`, subscribe fan-out | low–med |
| Bridge origin check/fan-out | `getpaseo/paseo` `websocket-server.ts` + `.origin.test.ts` (Apache-2.0) | loopback alias allowlist, port-strict checks, connected-clients fan-out | med |

Rejected: `minagishl/react-piano-roll` (falling notes only), `obs-websocket` (GPL-2.0 → ideas only),
`rpc-websockets` (LGPLv3), `Teskann/midiff` (no licence file).



## 5. Source policy (do not re-litigate)

- **Steal widely, integrate narrowly.** Any GitHub source is fair game if the net cost drops after
  licence + integration + rebase. GPL-3/MIT/BSD/Apache-2 are copyable with attribution; GPLv2-only
  and proprietary are read-only (Celeste = reference).
- **C++ imports are capped by rebase cost, not banned.** Done: `perotinus77` (recorder), `flappix`
  (transport). A third must *replace* something we already carry in a hot file. composer/Nytsai stay
  reference-only because their cost is measured, not because of ideology.
- **UI is sourced, not invented**: `ryohey/signal` (MIT, 2,418★) for piano-roll maths/rendering,
  `caribeedu/cadenza` (MIT) for practice matching. Candidates to evaluate: `g200kg/webaudio-pianoroll`
  (MIT, canvas roll with velocity lane).
- **One bridge server**, inside MuseScore. `mcp-musescore` and `musescore-pianoroll` are clients; the
  MCP server may relay, never serve a second endpoint.
