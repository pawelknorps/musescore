# Seam extensions — decision and spec

Status: agreed, not implemented. Scope: the read/write seam between MuseScore and out-of-tree clients
(8766 read + 8765 write, [`BRIDGE-PROTOCOL.md`](BRIDGE-PROTOCOL.md)).

## Principle

Attributing the measured **54 ms median / 139 ms p90** `liveNote` latency to "Qt's event loop" was
premature. That number is an unattributed sum of four stages: OS packet arrival, our MIDI callback,
the bridge emit, and client receipt. Until each stage carries a timestamp, the cause is unknown and
any fix is a guess.

The cheap fix is to **propagate the OS packet timestamp**, not to introduce a third runtime to sign
and maintain. CoreMIDI, ALSA and WinMM already hand us a hardware-derived time; crossing a process
boundary to re-derive it costs more than carrying it. Every extension below adds **zero new runtimes**
and **minimal C++ surface**; anything that needs a daemon, a sidecar process or a new IPC dialect is
out of scope.

## 1. Four-hop instrumentation

**Goal.** Attribute `liveNote` latency end to end from one physical probe run.

**Design.** Add optional monotonic microsecond fields to `liveNote`:

| field | written by | meaning |
|---|---|---|
| `t_driver` | server | CoreMIDI/OS packet timestamp |
| `t_midi_cb` | server | entry to our MIDI callback |
| `t_bridge_emit` | server | frame handed to the socket |
| `t_client_recv` | client | receive stamp, added by the consumer |

The first three are server fields; `t_client_recv` is added by the client, never fabricated server-side.
All are `_us` integers, an explicit exception to the "milliseconds only" rule in the protocol draft.
Absent fields mean "not instrumented", not zero.

Alignment bonus: CoreMIDI `MIDITimeStamp` is `mach_absolute_time()`, ALSA seq timestamps are
`CLOCK_MONOTONIC`, Windows is `QueryPerformanceCounter` — the same host clocks Ableton Link queries.
So `t_driver` converts through `beatAtTime(hostMicros, quantum)` to recover the exact beat even when a
frame arrives 140 ms late during a relayout. Latency becomes a display problem, not a timing loss.

**Acceptance.** One physical take produces frames where `t_driver ≤ t_midi_cb ≤ t_bridge_emit` and all
hops are monotonic; a report prints p50/p90 per hop (driver→cb, cb→emit, emit→recv) and the total.
A regression script fails if any hop is negative or a field disappears from an instrumented build.

**Does not.** No cross-machine clock sync, no clock-offset negotiation, no automatic latency
compensation, no third process to timestamp frames.

## 2. Anchor-based playhead

**Goal.** Stop streaming position every tick; keep the cursor correct without 30 Hz traffic.

**Design.** Emit an anchor frame on play, stop, seek and tempo change:

```json
{ "type": "transport.anchor", "host_ts_us": 123456789, "score_tick": 960,
  "tempo_bpm": 120 }
```

Clients advance locally in `requestAnimationFrame` against `performance.now()` and only correct when
measured drift exceeds ~2 ms. `position` stays for seek confirmation and legacy clients; it is no longer
the animation source. A `tempoMap` change must emit a fresh anchor, or clients integrate against a stale
tempo.

**Acceptance.** play/stop/seek/tempo-change each emit exactly one anchor; a 60 s steady playback run
stays within 2 ms of server truth without per-tick messages; an injected tempo change re-anchors within
one frame; dropping an anchor leaves the cursor stale but never jumps.

**Does not.** No server-side interpolation, no continuous tempo smoothing beyond emitted anchors, no
removal of `position`. Trade accepted: live position is client-computed, so a missed anchor shows a
stale cursor until the next event.

## 3. Monotonic `score_rev`

**Goal.** Make stale writes impossible to apply silently across the two ports.

**Design.** The server keeps an integer incremented on every undo-stack push. It is broadcast in 8766
state headers as `score_rev`, and required as `expected_rev` on 8765 writes. A write whose
`expected_rev` does not match the current value is rejected **before mutating anything**, returning the
current rev so the client can refetch.

Ordering rule: the 8765 post-write snapshot is authoritative. A read from 8766 may be one rev stale
during rapid edits; clients must not treat it as proof that a write landed.

**Acceptance.** Two interleaved edits from one client: the second with a stale `expected_rev` is
rejected and the score is byte-identical afterwards. Undo and redo each bump the rev by exactly one.
A write with a stale rev returns the current rev and mutates nothing.

**Does not.** Not a CRDT, no multi-client merge, no conflict resolution beyond reject-and-refetch, no
rev persisted into `.mscz`.

## 4. NDJSON capture and replay

**Goal.** Deterministic piano-roll tests without MuseScore or hardware.

**Design.** The client logs raw `liveNote` and transport frames, one JSON object per line, each with
its local receive timestamp. Replay reads the file at 1x or 100x into the piano roll. No server change
required, so this may proceed in parallel with the rest.

Cases to pin as fixtures: chord onset clustering (1–3 ms spreads must group as one chord), pedal
overlap (sostenuto/sustain across note-off), relayout stalls (frames arriving 140 ms late), and
duplicate or missing note-offs.

**Acceptance.** A recorded fixture replays to an identical, hash-stable piano-roll state at 1x and at
100x; each pinned case has its own fixture and asserts its expected grouping; 100x replay completes
without dropping or reordering frames.

**Does not.** No server-side capture, no audio recording, no claim that 100x replay preserves realtime
feel — it preserves ordering and timestamps only.

## 5. Serve the UI bundle from 8766

**Goal.** Ship the piano-roll/practice UI inside the one signed binary.

**Design.** An embedded HTTP route on the existing 8766 listener serves the built static bundle; the
WebSocket upgrade stays on the same port. Distribution remains one signed binary — no Electron/Tauri
wrapper, no extra notarisation, no extra permission prompts.

Security rules, non-negotiable: bind `127.0.0.1` only; resolve paths against a fixed root and reject
traversal (`..`, absolute, encoded separators); expose static GET/HEAD only, no write endpoints over
HTTP; the WebSocket token still guards the channel, so serving the bundle grants no editor access.

**Acceptance.** A fresh binary serves the bundle and a browser client can connect with a valid token;
traversal requests return 404 without touching the filesystem; every non-GET/HEAD method returns 405;
the listener refuses connections on a non-loopback address.

**Does not.** No HTTPS, no remote access, no dev server in production, no config UI, no second port.

## Guardrails

**Token bootstrap for the 8766-served bundle.** The WebSocket token must not be baked into static JS.
Serve a `Cache-Control: no-store` bootstrap response carrying a fresh per-launch token, so a stale
browser tab cannot reconnect to a restarted app and mutate a different score. Consequence: reloading a
stale tab requires re-fetching the bootstrap; a tab with only the cached bundle has no usable token.

**One monotonic clock domain.** `t_driver`, `t_midi_cb`, `t_bridge_emit` all sample the OS monotonic
clock (`mach_absolute_time` / `CLOCK_MONOTONIC` / `QueryPerformanceCounter`) — the same domain Link
queries — never wall-clock, which can jump under NTP. `t_client_recv` is stamped by the consumer in the
browser's `performance.now()` domain and must be interpreted with an offset, not compared directly.
Consequence: emit→recv cannot be subtracted without a measured offset; the four-hop report must list
that offset rather than silently mixing domains.

## Order of work

1. **Instrumentation first** — it decides the rest; the four-hop probe tells us whether anchors, the
   C++ path, or the client is the actual cost.
2. **Anchors** — depends on `t_driver` alignment to place `score_tick` correctly.
3. **`score_rev`** — independent of timing, but needs the state header shape settled by instrumentation.
4. **HTTP bundle** — last; it touches distribution and the listener, not the timing path.

**NDJSON runs in parallel throughout**: it needs no server change and pays off immediately as the
regression harness for the rest.
