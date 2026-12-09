# Fork briefing — MuseScore Studio, 2026-12-09

Self-contained handoff. Everything below is either verified against a live source (GitHub API, git,
local build) or explicitly marked **inferred/unverified**. Read the "Open decisions" section last.

---

## 1. Situation in one paragraph

A private **MuseScore Studio v4.7.8** fork is being built to ship things upstream deprioritises:
live keyboard feedback while playing/recording, realtime MIDI capture, and a transport/control
surface. Working state today: a 4-commit keyboard-highlight port and 10 harvested upstream PRs are
pushed to `pawelknorps/musescore` on top of a clean v4.7.8 `main`; a realtime MIDI recorder written
by a third party (`perotinus77`) is available under GPL-3 and is the likely "moat", but it is not
ours and not yet on our fork. An experiment is in flight that replays the same patch stack onto
upstream `main` (= 5.0.0-dev) to price a base switch.

---

## 2. Repositories, branches, SHAs (verified)

| Thing | Value |
|---|---|
| Local clone | `/Volumes/pawel_data/DEV2026/musescore test files/MuseScore` |
| Fork (ours) | `https://github.com/pawelknorps/musescore` (true GitHub fork of `musescore/MuseScore`) |
| Fork `main` | **v4.7.8** tag commit `f40e07642` (force-updated 2026-12-09) |
| Pushed branch | `fork/keyboard-highlight` — 4 commits (highlight port on v4.7.8) |
| Pushed branch | `harvest/upstream-4.7.8` — 14 commits, 50 files, +970/−173 vs v4.7.8 |
| Local only | `harvest/upstream-4.7.8-clean` (= the pushed harvest branch), `feat/piano-keyboard-playback` (older, stacked on perotinus77) |
| Docs worktree | `/Volumes/pawel_data/DEV2026/muse-docs`, branch `docs/fork-guide` (7 docs: README, ROADMAP, HARVEST, UPSTREAM-INTAKE, ARCHITECTURE, DEV, LICENSING, STRATEGY) |
| 5.0-dev probe worktree | `/Volumes/pawel_data/DEV2026/muse-main`, branch `future/upstream-main` from `upstream/main` `9d24320b1b` — **experiment running** |
| Third-party realtime fork | `perotinus77/MuseScore-Realtime`, tip `7d9fe03196`, branch `midi-realtime-4.7` |

Build environment: macOS, Homebrew Qt **6.11.1**, CMake + Ninja, build tree `build/ninja`
(Release, ~7.5 GB). Target is **`MuseScoreStudio`** (`MuseScore` does not exist, `mscore` is a phony
alias). Binary: `build/ninja/src/app/mscore.app/Contents/MacOS/mscore`. Full incremental build ≈
2,710 steps; clean build is long.

Quirk: `build/ninja/CMakeCache.txt` was generated for `DEV2026/MuseScore`; a symlink
`DEV2026/MuseScore → "musescore test files/MuseScore"` keeps it valid.

---

## 3. Verified upstream facts (musescore/MuseScore)

- Latest release **v4.7.8**, 2026-12-03. Releases: 4.7.0 (2026-05-13) → 4.7.8; 4.6.5 last of 4.6.
- **`main` is 5.0.0-dev** (`version.cmake` = 5.0.0), `9d24320b1b`, **4,323 commits ahead** of v4.7.8
  (and 1,519 behind it — 4.7.x is a separate release branch). **No 5.0 beta exists**: no tag, no
  `5.0` branch, no prerelease artefact, no `4.8` tag/branch. So "base on the official 5 beta" is not
  an available option today.
- **No piano roll** in any 4.x release. Community PRE PRs `#9109` (7k lines) and `#20852` closed
  unmerged; `#9109` closed 2026-04-16 with "the piano roll will need to be developed internally".
- Forum release plan (**unverified** — musescore.org is Cloudflare-blocked from this machine):
  4.8 in Feb 2027 (shared staves, dynamics/tempo automation, offsets, page locks), 5.0 in H2 2027,
  piano roll "later in 2027", internal work not started as of Oct 2026.
- Issue **#14428** ("keyboard panel shows played notes", the feature we ported) is `P2`, open since
  2022-11. Upstream declined the 2024 community design for performance/architecture reasons and
  never scheduled a replacement.
- **PR `#34351`** (lucribas) implements the same highlight idea; QA PASS on Win/mac/Linux
  2026-07-28, still open, `mergeable_state: dirty` (needs rebase). If it merges upstream, our port
  becomes redundant.
- The user's own upstream attempt **`#33721`** was closed 2026-06-09 in 48 h for *process* reasons,
  not code review: label `CLA not signed` + unfilled contributor checklist + an unrelated
  `docs/plan/*.md` file. No human review happened.
- Open PR audit (2026-12-09): **224 open PRs**; 52 title-relevant; 12 classified Tier A for us, 5
  Tier B (deferred), ~160 irrelevant (instruments, MusicXML/MEI, braille, translations, mobile).

---

## 4. What our own work actually is (verified)

Keyboard highlight port (`fork/keyboard-highlight`), 4 commits:
`activeNotesAtTimestamp()` on `PlaybackModel::originEvents` + `ActiveNoteInfo` through
`INotationPlayback`, consumed by `PianoKeyboardController`; per-instrument colour blending, note-name
labels, hand-split colouring. ~322 lines added, 9 files. Builds green on 4.7.8.

Harvest branch (`harvest/upstream-4.7.8`), 10 of 12 upstream PRs applied, one commit each:

| Applied | Note |
|---|---|
| #35968 realtime velocity reset | resolved conflict; does **not** break recorded accents (verified) |
| #32189 GM metronome pitches | clean |
| #34030 microtonal key sig | **inert** — adds `Note::effectiveCentOffset()` that nothing calls in 4.7.8 |
| #34909 pasted metronome marks | 1-line conflict |
| #34294 pedal release gap | clean; 4-line listener in `notationplayback.cpp` |
| #34796 section-break pauses | clean |
| #35873 unison MIDI zero-length | clean; rewrites note-off handling — needs unison export smoke test |
| #34706 compound articulations | clean |
| #35952 grace notes MusicXML→MIDI | squashed from a merge head |
| #35385 articulation channel metadata | dropped the `read500` path (5.x-only) |

Skipped, correctly: **#28148** (needs upstream's `VstSequencer::addNoteEvent`/`addControlChangeEvent`
refactor) and **#35736** (needs `scoreautomationcontroller.*` + 5.x ownership API).

---

## 5. What is NOT ours — `perotinus77/MuseScore-Realtime`

A **third-party** fork (not the user's). Contains ≈80 commits (2026-11-27 → 2026-12-08) implementing
polyphonic realtime MIDI recording: `src/engraving/editing/midirecorder.{cpp,h}` (1,164 + 85 lines),
`notationmidiinput.cpp` +482, quantize dialog QML, prefs, toolbar REC, tests (242 lines), plus small
playback hooks (+2 lines in `playbackmodel.cpp`). Net delta vs v4.7.8: **104 files, +2,723/−640**
(includes README/branding/CI/icon noise).

Why it matters: it is exactly the "realtime capture" capability that would differentiate our fork,
and it is GPL-3-compatible, so it can be imported **with authorship intact** (cherry-pick / branch
carry preserves author metadata; a squashed import would not).

Behavioural note: preview notes are transient and deleted on note-off, so recording does not light
the keyboard; `midirecorder.cpp` stores velocity from its own captured events, so the upstream
#35968 velocity reset (gated by `isNoteInput`, false while recording) does not affect it.

Decision taken: **port it with attribution.** Not yet executed.

---

## 6. Third-party inventory and verdicts (verified bases/licences)

| Source | Base / licence | Verdict |
|---|---|---|
| `pianomania-gg/composer` | v4.7.4, GPL-3.0, **not** a GitHub fork, 1,064 files +210k/−10k | Harvest only the **test harness as spec**: 52 QTests in `src/importexport/midi/tests/midiexport_timing_tests.cpp`, harness `testbase.*`, 38 fixture `.mscx`. Their tests encode *their* engine's ticks; the export engine, `pm` layout and MEI blocks depend on new DOM props → reject. |
| `flappix/MuseScore-mcp-fixes` (`mcp`) | v4.7.7, GPL-3.0, true fork, 26 files +517/−33, single squashed commit | **Only genuinely cherry-pickable source**, applies cleanly to 4.7.8. Transport/mixer endpoints as registered actions (`play`, `stop`, `setLoop`, `setPlaybackSpeed`, `setStaffMix`, `setMetronome`, `setVoicePlayback`). **No `seek`/`playbackPosition`** — that gap is ours to fill. Additive to the user's `~/Code/mcp-musescore` (73 tools, all notation). |
| `Celeste-fr/MS3-MS4playback-SSO` | MS 3.7, **GPLv2 → incompatible with GPLv3** | Ideas only, no code. Branches: `onset-model` (measured attack onset + transition glide), `reattack-split` (physical re-attack vs short bow), `live-audio-guard` (chunk oversized audio blocks, sanitise non-finite samples). Only `live-audio-guard` maps to 4.7 — and our strategy says do not touch the audio engine. |
| `caribeedu/cadenza` | MIT, MS4 QML plugin + Tauri app | Design reference: per-note `{pitch, offset_ql, duration_ql, track, staff}`, asymmetric onset window `[-0.82·tol, +1.38·tol]` (tol≈130 ms), consumed-note set, `POST 127.0.0.1:8765/score`, advisory validation (never stalls). |
| `tthaishanlu99/musescore-piano-practice` | licence unverified, plugin + Python | Take the `/target {groupIndex, remaining, detected, finished}` contract only; their model drops ties/voices and stalls on unmatched notes. |
| `Martchus/pianobooster-ng` | licence unverified, native, hosts MuseScore | Blueprint for `FollowYouTracker` (pause on miss, resume on chord, `tieBack()` exclusion). Needs C++. |
| `llmmgit/MuseScore-ESP32-Piano-LED` | external | UDP LED state frames; cheap bridge add-on, optional. |
| `Nytsai1029/MuseScore-EngraveImproved` | 4.6.5, GPL-3.0, custom `.msdz` format, 358 commits | Rejected: engraving-only, pre-notificationscene layout, no piano/playback work, format incompatible. |

---

## 7. Strategy currently on the table (docs/fork/STRATEGY.md)

Position: **patch-stack fork, not architecture fork.**

- **Base**: ship on 4.7.8; `main` (5.0.0-dev) is a *probe branch only*; no tag = no shipping base.
  Switch rule (mechanical): newest tag whose patch replay ≤2 working days and ≤3 hot-file hunks.
- **Budget**: ≤3 hunks / ≤~400 lines inside hot files (`playbackmodel.cpp`,
  `notationmidiinput.cpp`, `notationplayback.cpp`, `importexport/midi/*`, `pianokeyboard/*`);
  additive code effectively uncapped; total diff <6k lines as secondary guard.
- **Rebase**: weekly CI dry-run of the patch stack against `main` and the newest tag; real rebase
  only when a tag is needed. Monthly rebase ritual rejected as waste.
- **Three bets + one moat**: live visual feedback (**differentiator, 10-second demo**), realtime
  capture (**moat and main risk**), control surface (MCP). **MIDI export fidelity demoted** — 6 of
  our 12 harvest PRs are upstream's own export work and get superseded; take theirs when tagged.
- **Not bets**: piano roll (upstream reserved it), engraving/layout, MEI, mobile/web, custom file
  formats, **audio-engine patching** (no `live-audio-guard` port; undo-corruption reports would kill
  credibility).
- **Ops gaps identified**: macOS signing/notarization, crash bundles, MCP websocket token+origin
  check, trademark-safe distribution name, corresponding-source tarball (GPL).

Oracle pressure-test (adversarial) agreed on budget/cadence but argued: rebase cost scales with
*hot-file overlap*, not lines (~10 days/yr at 6k lines, ~85 days/yr at 20k, concentrated in hot
files); MIDI export is a trap; realtime capture is the moat but the risk; the most likely death is
**maintenance starvation from having no users**.

Counter-evidence to one oracle claim: sound is **not** gated on proprietary MuseSampler —
`share/sound/MS Basic.sf3` (51 MB) and `FluidR3Mono_GM.sf3` (24 MB) ship in-tree, so the fork plays
GM audio out of the box.

---

## 8. Open decisions (the actual ask)

1. **Base**: v4.7.8 (recommended) vs `main`/5.0.0-dev. Pending evidence: the `future/upstream-main`
   replay+build experiment — is porting the 104-file delta onto 5.0-dev a 1-day, 1-week or rewrite
   job? Hot-file deltas 4.7.8→main measured: pianokeyboardview *identical*, controller +274 B,
   playbackmodel +763 B, notationmidiinput +880 B, notationplayback +1,771 B, exportmidi +25 B.
2. **Realtime recorder**: import perotinus77's ~80 commits with attribution (decided, not executed)
   vs write our own vs leave out. Risk: unvetted third-party code in the most fragile subsystem
   (audio/undo); upside: 3 weeks of work already exists.
3. **MCP surface**: in-tree (plugin API commits, part of the patch budget) vs out-of-tree bridge
   (keeps the budget clean, limits reach). Today `mcp-musescore` is out-of-tree with 73 tools and no
   transport endpoints.
4. **Distribution**: macOS-only first vs all three platforms; signing/notarization cost; product
   name (MuseScore trademark).
5. **Scope**: confirm the three bets, or add practice/score-following (designs exist, effort is in
   the bridge), or attempt a piano roll after all (6–12 months, blows the budget).
6. **Rebase automation**: build the weekly dry-run CI now, or after the first real rebase.

---

## 9. Risks, ranked

1. No users → no bug reports → rebase tax paid from feature budget → drift → death.
2. Realtime capture correctness (undo/redo, ties, triplets, polyphony) is hard to test alone;
   one data-loss report is fatal to a "less stable" fork's credibility.
3. Third-party code provenance: perotinus77's recorder is unvetted; review cost may equal rewrite.
4. Upstream moves: `#34351` merge would supersede our highlight; 4.8/5.0 will shift playback APIs.
5. Distribution: unsigned macOS builds are blocked by Gatekeeper; no crash reports without work.
6. Licence: GPL-3-only is fine for import; **Celeste is GPLv2 — ideas only**; MuseScore name is a
   trademark.

---

## 10. Pending experiments / immediate queue

- **future/upstream-main**: apply 104-file delta onto `9d24320b1b`, resolve, configure, build with
  Qt 6.11.1 → verdict on a 5.0 base. (running)
- Build verification of the pushed `harvest/upstream-4.7.8` on clean v4.7.8. (running)
- Merge `perotinus77` tip + our harvest branch into `fork/experimental`, resolve the single expected
  clash in `notationmidiinput.cpp`, build, push. (queued behind the builds)
- Live-input keyboard highlight: add `liveNotesChanged` on `INotationMidiInput`, emitted from
  `doProcessEvents`/`releasePlayingNotes`; `PianoKeyboardController` already subscribes to
  `midiInput()->notesReceived()` (currently maps to `KeyState::Selected`). ~150 lines in
  `notationmidiinput.cpp` — inside the hot-file budget, needs a decision on the hunk cap.
