# Rust boundary: where it fits, where it does not

Decision record. Scope: whether to introduce Rust into the fork. Written to stop a rewrite argued
from vibes, not measurements.

Status: accepted 2026-12-09. Revisit only under the triggers named in §2.

## Context

- C++ 4.7.8 fork; bridge 8766 (read + transport), plugin 8765 (write). TS piano roll ~72 kB, 68
  tests. Python MCP (88 tools) + perfcap. Regression harness.
- Live MIDI path measured: virtual CoreMIDI source → MuseScore → `liveNote` at the WebSocket client.
  Median **54 ms**, p90 **139 ms**, min 22.5 ms, outliers 0.4–1.5 s aligned with UI relayout just
  after score load.
- Bridge frames are JSON; `liveNote` carries **no source timestamp**.
- MuseScore's audio clock is sample-locked in the audio callback; playback position is emitted on a
  timer.

## 1. What the numbers prove, and do not

54 ms is **not** evidence of a Qt event-loop bottleneck. It is the sum of at least five
un-instrumented stages: CoreMIDI delivery, MuseScore's MIDI/notation thread hop, `liveNote`
construction, JSON serialisation, socket write + client read. The measurement is arrival time at
the client — every stage is inside the number, none is separated.

No attribution is possible from this figure alone, so **no Rust decision may precede instrumentation**.
The measurement needed:

1. CoreMIDI packet timestamp at callback entry (source clock).
2. Wall clock at `liveNote` emission, inside MuseScore.
3. Wall clock at socket write.
4. Client arrival time (already have).

Four stamps per event give per-stage deltas. Until then "the event loop is slow" is a guess. The
0.4–1.5 s outliers are already explained by relayout — a scheduling artefact, not MIDI throughput,
and Rust would not remove it.

## 2. Where Rust genuinely fits

Both candidates are **outside** MuseScore, and each needs a trigger, not a hunch.

**(a) MIDI router/daemon.** Owns hardware ports; stamps every event with the CoreMIDI packet
timestamp at arrival; fans out to MuseScore (via virtual port), perfcap, and any future DAW/Link
bridge. Value is not speed — it is a **single timestamp authority** and N-consumer fan-out that no
single app can provide while also owning its own port. It removes the duplicate-port and
port-stealing problem by construction.

Trigger: measurement §1 shows latency is dominated by CoreMIDI/port ownership or fan-out contention,
**and** a second consumer (perfcap + DAW + practice) actually needs the same stream. If only
MuseScore consumes it, a router is an extra process for nothing.

**(b) MIDI state/diff engine.** A high-throughput note-state model for the editor, only if the TS one
becomes the bottleneck. Rust buys predictable tails and cheap incremental diffs at scale.

Trigger: the TS piano roll shows measurable jank or diff cost on real orchestral/big-band scores
(profiled, not felt), and the fix is not a data-structure change available in TS. 72 kB and 68 green
tests are not a problem to solve.

## 3. Where it does not fit

- **The app / audio engine.** MuseScore is the notation engine, sample-locked in the audio callback
  already. Rust cannot improve a clock that is already correct, and replacing any of it is a rebase
  tax with no user-visible win.
- **The piano roll today.** ~72 kB, tested, no profiled perf problem. Rewriting a working component
  is the definition of a rewrite for the wrong reason.
- **The bridge protocol.** JSON over WebSocket is a **wire contract**, not an implementation. The
  language behind the socket is irrelevant to every client. Changing the protocol to suit a language
  is backwards.

## 4. The cheaper fix that beats Rust

Carry the **source timestamp** through `liveNote` and the bridge. Add `sourceTs` (CoreMIDI packet
time) and emit it alongside the event; the client subtracts to get true end-to-end latency, and
perfcap becomes sub-millisecond because it measures the source clock, not arrival jitter.

This converts "arrival latency" into "timestamp accuracy" — the actual metric — with **no new
runtime, no new binary, no new hop**. Cost: one field in the protocol and one clock source at the
CoreMIDI callback. It is a prerequisite for judging §2(a), not an alternative to it.

## 5. Cost of a Rust sidecar

- Third binary to sign and notarise on three platforms (macOS notarisation alone is recurring work).
- One more hop and one more failure mode between hardware and app.
- Separate CoreMIDI permission prompts; users grant access twice.
- Duplicate port ownership unless the sidecar fully owns ports — i.e. an all-or-nothing migration.
- Support surface for a solo maintainer already gated on the capture→edit loop.

## 6. Decision

- **No Rust rewrite.** Not of the app, audio engine, piano roll, or bridge.
- **Timestamp propagation first** (§4): add `sourceTs` to `liveNote` and the bridge, instrument the
  four stages, re-measure.
- **Rust router only if** measurement shows hardware/port ownership is the bottleneck **and**
  multi-consumer routing is actually needed. Otherwise the timestamp fix stands alone.
