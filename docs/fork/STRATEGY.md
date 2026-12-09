# Fork strategy

Position: **patch-stack fork, not an architecture fork.** Run ahead of upstream in a few areas; do
not become a second product. Every accepted decision below names its user-visible consequence.

## Unlock chains

What each asset actually makes possible. A feature that does not appear here is not being built.

| Asset | What it unlocks | User-visible consequence |
|---|---|---|
| Recorder → bridge → piano roll | Perform in, inspect immediately, fix timing/notes without notation gymnastics | jazz/pop writers skip the DAW round-trip |
| Bridge (`position` + `liveNote`) → practice UI | Follow-You practice over any score, no C++ | teachers, students, sight-readers practise against real repertoire |
| MCP → plugin write (8765) → `note_at` verify | Closed-loop agent composing: edit bar 9, seek, play, verify the exact pitch/duration landed | an agent can prove an edit worked, not just issue it |
| Ableton Link | MuseScore joins a DAW session as a clock participant | the fork stops being an isolated engraving island |
| Regression harness | Cheap, predictable rebases | decides whether the fork survives past year one |

## Source policy: steal widely, integrate narrowly

A borrowed asset must reduce total effort after licence, integration and rebase cost.

- **Licence gate.** GPL-3-compatible (GPL-3, MIT, BSD, Apache-2) copies with attribution; **GPLv2-only
  and proprietary do not** — read ideas, reimplement (Celeste playback is GPLv2: reference only).
- **Attribution mandatory**: `Source: <repo>@<sha>` trailer, licence headers kept, entry in `HARVEST.md`.
- **C++ imports capped by rebase cost, not banned.** Two done (`perotinus77` recorder, `flappix`
  transport); a third only if it *replaces* something already carried in a hot file.
- **UI comes from web/TS sources** — canvas grids, piano-roll maths, interaction are commodity.
- **One bridge, one server.** The WS server (8766) lives inside MuseScore; `mcp-musescore` and the
  piano roll are clients. The QML plugin channel (8765) is the write path — not a second server.
- **Rust boundary.** Where Rust fits (a MIDI router, gated on measurement) and where it does not (the
  app, audio engine, piano roll, bridge protocol): [`RUST-BOUNDARY.md`](RUST-BOUNDARY.md).

## Base policy (measured 2026-12-09)

**v4.7.8 is the shipping base.** `main` is 5.0.0-dev: 4,323 commits ahead, no tag, no beta artefact,
daily refactors, and `src/framework` moved into the `muse` submodule — supporting it means forking a
second repo before the first feature ships. Rejected. Revisit only when upstream tags 4.8/5.0.

Our delta is a replayable patch stack (`v4.7.8 → tip` = 104 files, +2,723/−640), not a rewrite.
`future/upstream-main` stays a parked probe, not a product.

**Base-switch rule (mechanical):** move the shipping base to the newest tag whose patch-stack replay
costs ≤ 2 working days and needs ≤ 3 hot-file hunks. Until then, 4.7.x.

## Sequencing

Phases are gated. Do not start the next until the previous acceptance criteria hold.

**2a — harden writes before adding features.** No new tools until:
- a rejected plugin write rolls back cleanly in the piano-roll UI;
- per-gesture undo maps 1:1 onto MuseScore's undo stack;
- the `replaceNotes` single-velocity-per-chord limit is either fixed or blocked in the UI with a
  clear message.

**2b — close unverified edges in one pass.** Physical MIDI test for `liveNote` latency and keyboard
feedback; chunked score dumps stress-tested on large orchestral/big-band scores; Link wired into the
practice metronome. The seam work this unlocks — instrumentation, anchors, `score_rev`, NDJSON, the
8766-served UI bundle — is specified in [`SEAM-EXTENSIONS.md`](SEAM-EXTENSIONS.md).

**2c — prune the MCP surface.** 87 tools inflate token overhead and maintenance. Group into ~15–20
high-leverage composites as the default profile; demote primitives to an `advanced` namespace.

**3 — signed binaries.** Notarised macOS builds plus Windows/Linux packages; auto-update opt-in; issue
tracker with an explicit known-limitations list. This is the gate to external users.

**4 — fork-only differentiators last.** Dual export (notation + performance MIDI), Link Audio,
score-following. Only after the capture→edit loop is signed and stable. Durability of the raw take
rides with 2b and pays off here: the non-destructive `.perf.json` sidecar that survives quantisation
and can be re-applied — [`PERFORMANCE-SIDECAR.md`](PERFORMANCE-SIDECAR.md).

## Still missing

No hedging — these are gaps, not nice-to-haves:

- Transactional undo/rollback parity with what `.mscz` save round-trips guarantee.
- Physical verification of `liveNote`, keyboard feedback, and chunked score dumps.
- A unified seam client so external tools need not speak two ports (8766 read + 8765 write).
- Distribution and compliance hygiene: Developer ID signing, installers, GPLv3 source-release
  automation, branding distinct from MuseScore marks.

## Risks

- **Compounding rebase tax.** Rule: reject any C++ change that could live across 8766/8765. Monthly
  rebases, gated by the harness — not by discipline.
- **Dual-port state drift.** The 8765 post-write snapshot is the authority; reads from 8766 may be
  stale during rapid edits. Treat the write snapshot as truth.
- **Solo-maintainer bottleneck.** Freeze scope at the capture→edit loop until external users run
  signed builds. No phase 4 work before then.
- **GPLv3/trademark exposure** on binary distribution. Ship corresponding source with every binary;
  keep branding distinct.

## Rules that make it survivable

- **Diff budget, hunk-based.** ≤ 3 hunks and ≤ ~400 changed lines inside hot files
  (`ARCHITECTURE.md`); additive surfaces (new files, Q_INVOKABLEs, QML, modules) effectively uncapped;
  total diff under ~6k lines. Enforced by a weekly diff report. Optimise for isolation, not line count.
- **Rebase cadence, tag-driven.** Weekly CI replays the patch stack onto `main` and the newest tag and
  reports conflicts/hunks. Rebase for real only when a tag is needed or the dry-run cost is under
  threshold. Rebase = replay one commit per source (`UPSTREAM-INTAKE.md`).
- **Feature flags, default off** (`fork/experimental/<name>`). The fork must stay usable as plain
  MuseScore with flags off. Free A/B when something regresses.
- **Test gate.** Merge requires: clean build (macOS first), MIDI-export harness passes, scripted
  smoke test (open → play → record 8 notes → export → reopen → undo/redo), real-time stress run for
  audio changes.
- **Not bets:** MIDI export fidelity (upstream owns the file; take their fixes, do not maintain a
  rival), piano roll, layout/engraving, MEI, mobile/web, custom file formats. Audio engine gets
  notation-layer changes only.
