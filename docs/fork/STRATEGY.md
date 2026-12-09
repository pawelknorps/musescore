# Fork strategy

Position: **yes, but as a patch-stack fork, not an architecture fork.** The goal is to run ahead of
upstream in a few areas, not to become a second product.

## Source policy: steal widely, integrate narrowly

We take code from anywhere on GitHub when it is cheaper than writing it, but every import must pass
one test: **does it reduce total effort after licence, integration and rebase cost?**

- **Licence gate.** GPL-3-compatible (GPL-3, MIT, BSD, Apache-2) can be copied with attribution;
  **GPLv2-only and proprietary cannot be copied** — read the ideas, reimplement if needed
  (Celeste's MS3 playback work is GPLv2: reference only).
- **Prefer proven over clever** — a battle-tested renderer beats hand-rolled math even if adapting
  costs a day.
- **Attribution is mandatory**: `Source: <repo>@<sha>` in the commit, licence headers preserved in
  adapted files, and an entry in `HARVEST.md`.
- **C++ imports are capped by rebase cost**, not banned. Two are done (`perotinus77` recorder,
  `flappix` transport). A third is allowed only if it *replaces* something we already carry in a hot
  file. composer/Nytsai stay reference-only because their cost is measured (210k lines / custom
  format), not on principle.
- **UI comes from web/TS sources** — canvas grids, piano-roll maths and interaction are commodity.

**One bridge, one server.** The WebSocket server lives inside MuseScore. `mcp-musescore` and the
piano roll are both clients; the MCP server may relay events but never stands up a second endpoint.

## Priority: new quality and functionality fast

Maintenance is a constraint, not the objective. Two defaults are therefore flipped:

1. **5.0-dev (`main`) is a real candidate**, not just a canary. If `future/upstream-main` compiles and
   launches, we inherit 4,323 commits of upstream work (5.0 engine, automation, later playback/layout
   fixes) now instead of waiting for a 2027 tag. We pin to a known-good `upstream/main` SHA and bump
   only when we want new upstream features. Fallback to 4.7.8 if 5.0-dev is crashy or breaks the
   recorder. (Experiment status: the recorder delta applied to `9d24320b1b` as one commit
   `e0a6ac146d`; build pending.)
2. **Only four primitives live in-tree.** Everything else is built outside the C++/Qt/Ninja loop:

| In-tree primitive | Why it must be C++ |
|---|---|
| Realtime MIDI recorder (perotinus77 import) | writes the score, needs undo/redo |
| Live note stream + keyboard highlight | needs MIDI-in + playback state |
| Transport / seek / mixer actions | reaches `PlaybackController` |
| Event/state bridge (WS/HTTP push of played notes + cursor) | source of the live stream |

Everything above them — AI edit-and-listen loops, external piano roll / MIDI editor, practice /
follow-you mode, MCP orchestration — is TypeScript/Python/Web against the bridge. That is where
"fast" comes from: no recompile, no rebase conflict, and nothing to unwind when upstream ships its
own piano roll.

## Base policy (measured, 2026-12-09)

| Candidate | Facts | Verdict |
|---|---|---|
| **v4.7.8** (2026-12-03) | newest tag; `4.7` release branch keeps receiving patch releases | **Shipping base** |
| `main` = **5.0.0-dev** | 4323 commits ahead of 4.7.8, no prerelease build published, continuous refactors | **Tracking base only** — never ship it |
| 4.8 / 5.0 beta | **does not exist**: no tag, no branch, no prerelease artefact | nothing to base on |

There is therefore no "official 5 beta" to take. `main` is 5.0 development.

Our own delta is small enough to matter: `git diff v4.7.8 7d9fe03196` = **104 files, +2,723/−640**,
of which the recorder is a new module (`src/engraving/editing/midirecorder.{cpp,h}`, 1,249 lines),
`notationmidiinput.cpp` gains +482, and `playbackmodel.cpp` gets +2. That is a replayable patch
stack, not a rewritten application.

How portable our work actually is to `main` (file sizes, 4.7.8 → main):

| File | Delta |
|---|---|
| `.../pianokeyboard/pianokeyboardview.cpp` | **identical** |
| `.../pianokeyboard/pianokeyboardcontroller.cpp` | +274 B |
| `src/engraving/playback/playbackmodel.cpp` | +763 B |
| `src/notation/internal/notationmidiinput.cpp` | +880 B |
| `src/notation/internal/notationplayback.cpp` | +1,771 B |
| `src/importexport/midi/.../exportmidi.cpp` | +25 B |

So `main` is not a rewrite, and the keyboard port probably applies to it. Rule: keep a
`future/upstream-main` branch that replays the whole patch stack onto `main` on a schedule. It is a
probe, not a product: it tells us the day a base switch becomes cheap, without betting the fork on
unreleased code.

**Base switch rule** (mechanical, no judgement calls): switch shipping base to the newest tag whose
patch-stack replay costs ≤ 2 working days and needs ≤ 3 hot-file hunks. Until then, 4.7.x.

`main` is out of scope as a shipping base **by definition**: no tag, no beta artefact, 5.0.0-dev
changes daily.

**5.0-dev evaluated and rejected (2026-12-09).** The recorder delta did apply to `9d24320b1b` with
zero rejected hunks (`e0a6ac146d`), but the base fails on three compounding facts:

1. API drift in the framework — the recorder's call sites hit the new `rcommand` API
   (`dispatch(const char[8])` is rejected; `dispatch(const Command&, Params&)` is required now).
2. Build environment instability on that tree (`sccache: failed to zip up compiler outputs`).
3. **`src/framework` moved into the `muse` submodule** (`muse_framework@fa094692`, mounted at
   `muse/`). The MCP bridge depends on `muse/framework/network/api/websocketserverapi.*`, so
   supporting it means forking a second repository and bumping gitlinks — pure tax before the first
   feature ships.

Revisit only when upstream tags 4.8/5.0. `future/upstream-main` is parked; worktree
`/Volumes/pawel_data/DEV2026/muse-main` can be removed.

## The three failure modes

1. **Rebase debt.** Every line we diverge in has to be re-merged at every upstream release. The
   Nytsai fork (4.6.5, custom `.msdz` format) is already unmergeable; the composer fork (4.7.4,
   210k added lines) would take a quarter to rebase. Cost grows super-linearly with diff size.
2. **Silent breakage.** A "less stable" fork loses users when playback, MIDI export or file save
   quietly breaks. Without an automated gate, instability becomes data loss.
3. **Scope creep into the areas upstream owns.** Engraving layout, notation UI and the audio engine
   are the most heavily churned code. Forking there means re-solving upstream's problems weekly.

## Rules that make it survivable

### 1. Diff budget — hunk-based, not line-based

Rebase cost is not linear in lines; it is driven by overlap in files upstream also edits. Rules:

- **≤ 3 hunks and ≤ ~400 changed lines inside hot files** (`ARCHITECTURE.md`).
- Additive surfaces (new files, new Q_INVOKABLEs, QML, new modules) effectively uncapped.
- Total diff under ~6k lines as a secondary guard.
- Enforced by a weekly diff report, not by discipline.

Corollary: a 2k patch concentrated in `playbackmodel.cpp` is more expensive than 6k of additive
code. Optimise for *isolation*, not for line count.

### 2. Rebase cadence — tag-driven, with a weekly dry-run

Monthly rebase is the wrong ritual: upstream ships ~8–9 trivial patch tags and 2–3 minor tags per
year, so a monthly merge burns capacity for nothing. Instead:

- **Weekly** CI job replays the patch stack onto `main` and onto the newest tag, and reports
  conflicts/hunks. Cost is measured continuously instead of being discovered painfully.
- **Rebase for real** only when we need a tag (security, crash fix, feature we want), or when the
  dry-run cost is under the switch threshold.
- Rebase = replay commits in dependency order (one commit per source, see `UPSTREAM-INTAKE.md`).

### 3. Feature flags, default off

Every experimental feature lands behind a config preference (`fork/experimental/<name>`), default
off. The fork must remain usable as plain MuseScore Studio with flags off. That also gives us an
instant A/B when something regresses.

### 4. Test gate

A merge to the fork branch requires:
- `MuseScoreStudio` builds clean (all platforms eventually, macOS first),
- the MIDI export harness suite (pattern from the composer fork) passes,
- a scripted smoke test: open score → play → record 8 notes → export MIDI → reopen → undo/redo,
- for playback/audio changes: a real-time stress run (loop a dense score 10×, watch for dropouts).

### 5. Scope: three bets, one moat

| Bet | Why upstream is slow | Our ceiling |
|---|---|---|
| **Live visual feedback** (keyboard) | `#14428` P2 since 2022; design declined 2024; unowned | played + live-input highlighting, per-instrument colour, playback cursor — **the differentiator, visible in 10 s** |
| **Realtime MIDI capture** | niche, no owner, needs hardware testing | full polyphony, triplets, split point, latency compensation, correct undo — **the moat, and the main risk** |
| **Control surface** (MCP/websocket) | plugin API not a priority | transport, loop, speed, mixer, metronome, `seek` |

Deliberately **not** a bet: **MIDI export fidelity.** Upstream owns that file and ships monthly;
6 of our 12 harvest PRs are their own export fixes, so each one is deleted upstream within a few
releases after we paid conflict tax in their most-churned code. Take their fixes when a tag lands,
do not maintain a rival implementation.

Also not bets: piano roll (reserved upstream for "later 2027", 6–12 months of work), layout/engraving,
MEI, mobile/web, custom file formats.

**Audio engine: notation layer only.** No `live-audio-guard`-style patch to the synthesis path, no
buffer-chunking changes. Audio/latency/undo is MuseScore's least reproducible subsystem, and one
"undo corrupted my take" report ends a "less stable" fork's credibility. The bundled `MS Basic.sf3`
and `FluidR3Mono_GM.sf3` mean the fork produces sound without the proprietary MuseSampler, so this
costs us nothing for GM playback.

### 6. Distribution

- Version scheme `4.7.8-xN` so users instantly see the base.
- Nightly builds per platform; release notes generated from commit trailers (`Upstream-PR:`,
  `Source:`), so provenance is also the changelog.
- Ship corresponding source with every binary (GPL obligation, already noted in `LICENSING.md`).

### 7. Upstream relationship

Send back the small, uncontroversial fixes (CLA signed, literal PR template, minimal diff). Every
fix accepted upstream deletes a patch we would otherwise carry forever. Track supersede conditions
in `ROADMAP.md` (e.g. drop our keyboard port if `#34351` merges).

## What "blink into the future" means concretely

The fork should feel like the next minor release: same files, same UI, but the keyboard lights up
while you record, MIDI exports stop mangling unisons and grace notes, and an agent/DAW can drive
transport. Not a different program.

## Open questions

- Do we take upstream 4.8 (Feb 2027) as the base, or stay on 4.7.x until 4.8.2? 4.8 brings
  dynamics/tempo automation, which interacts with our playback patches.
- Does the realtime recorder get an audio-engine patch (latency, buffer chunking from
  `live-audio-guard`) or stay at the notation layer? That decision defines the diff budget.
- Is the MCP surface in-tree (plugin API commits) or a plugin + bridge outside the tree? Outside
  keeps the budget clean but limits what we can expose.
