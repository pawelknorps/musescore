# Ableton Link — design and policy

Scope: optional Link session sync for the fork. Phase 1 is transport and tempo only. This document is
policy, not API docs; it records what we will build, what we refuse to build, and what the user sees
when each rule fires.

## Provenance

| Item | Value |
|---|---|
| Library | `Ableton/link`, tag `Link-4.1.1` |
| Licence | GPL-2.0-or-later — compatible with our GPL-3 |
| Dependencies | standalone Asio only (BSL-1.0) |
| Rejected | `Void-LinkAudio` — adapter demo (Max/Pd/TouchDesigner/VCV), not a library. Root `LICENSE` is v2-only text while sources say or-later. Do not copy from it. |

Vendored as `thirdparty/link` with the licence file and tag pinned. No patch set; upstream `link` is
built unmodified so a future bump is a directory swap.

## What each side knows

| | MuseScore | Link |
|---|---|---|
| Tempo | tempo map, baked at `PlaybackModel::reload` | one BPM number |
| Position | score ticks, sample-locked clock | beat/phase within a quantum |
| Structure | meters, repeats, jumps | none |
| Transport | local `play/pause/stop/seek` | `isPlaying` |
| Live tempo change | `setTempoMultiplier` only | tempo is the shared value |

The intersection is {tempo, isPlaying, beat phase}. Everything below follows from that.

---

## 1. Tempo policy

Options considered:

| Option | Behaviour | Why not |
|---|---|---|
| (a) Follow Link only for single-tempo scores | exact tempo match, else no sync | Excludes most real scores; mode silently disappears |
| (b) Multiplier derived per section | per-marking ratio to Link BPM | Requires a mapping table nobody asked for; accel/rit undefined |
| (c) **Link BPM = score BPM at playhead; multiplier drives the rest** | we publish the playhead tempo into the session, then scale all baked tempi by `linkBpm / scoreBpmAtPlayhead` | — |

**Recommend (c).** One number, no per-section table, and it uses the only live tempo lever the engine
has. On join, the tempo at the playhead becomes the session tempo we offer; from then on the shared
BPM is authoritative and the score's own markings keep their *relative* shape.

`setTempoMultiplier` is cheap and does not reload the model, so tempo updates can arrive continuously
(throttled to 10 Hz) without touching the audio callback. `PlaybackModel::reload` is never called to
apply a Link tempo — that would rebake events and glitch playback.

User sees: the tempo field becomes read-only and shows the effective BPM; the score's own marking
still shows in the score text. A 120 BPM marking in a 100 BPM session plays at 83% and the field reads
`100 BPM (Link)`.

Consequence to accept: a score with accel/rit is scaled as a whole; the written shape is preserved but
absolute timings move with the session. That is the smallest honest behaviour, not a tempo-map
translation.

## 2. Meter and quantum

Link's quantum is a single beat count used for phase grouping; the score has meters that may change.

| Score | Quantum | Result |
|---|---|---|
| constant 4/4 | 4 | bar-aligned |
| constant 3/4, 5/4, 7/8 (≤ 12) | numerator | bar-aligned |
| changing meters | 4 | beat-aligned only, no bar guarantee |
| pickup / anacrusis | 4 | first bar not aligned; documented |

**Recommend: quantum = meter numerator when the meter is constant and ≤ 12, otherwise 4.**
Mixed-meter scores never block; we downgrade the claim from "bar sync" to "beat sync" and say so.

Mismatch handling: one non-modal notice, once per session — *"Link peers are using a 4-beat quantum;
this score is 7/8. Bar lines will not line up."* We do not auto-change the peer's quantum (that would
move everyone else's bar lines) and we do not rewrite meters.

User sees: count-in clicks and bar-1 alignment coincide only in constant-meter scores; in mixed meter
they get a warning toast and correct beats but unaligned bar lines.

## 3. Start, stop, count-in

Link allows any peer to start or stop. Notation editing must not be hijacked by a stranger's transport.

Decision:

- **Local transport leads by default.** `play/pause/stop` from our UI still do what they do locally and
  publish to the session via `setIsPlaying`.
- **Following is opt-in per session** (`Sync transport` checkbox, default on, persisted). When off we
  contribute tempo and play state but never adopt a peer's start/stop.
- When following is on and the transport is idle, a peer start starts playback. We never move focus,
  never change the selection, and never abort an in-progress edit gesture; an edit in progress keeps
  its undo group and playback begins underneath it.
- **Count-in is local and pre-session.** Count-in is engine-side, second-based, and happens before the
  shared timeline exists. We do not publish `isPlaying` during count-in and do not follow peers.
  When the count-in ends we join at the next quantum boundary. Worst case that is one beat late — the
  user hears their click alone and enters the session on the next beat 1.
- **Peer starts while we edit a modal dialog** (text entry, plugin): we follow, audio starts, the dialog
  stays. No focus theft; the transport bar shows "playing (Link)".

User sees: pressing play starts everyone who follows; a peer's stop stops us; with count-in on, entry
into the session can lag the click by up to one beat. That lag is documented, not hidden.

`pause` is local-only: Link has no pause concept, so pausing leaves the session "playing" for others
until we stop or resume. The UI says "paused (session still playing)".

## 4. Phase alignment vs latency

Beat alignment is not sample alignment. Link gives a coarse shared beat reference over the network;
the engine clock is sample-count-locked inside the audio callback (`ContextPlayer`/`PlayheadNode`).

| Quantity | Value | Meaning |
|---|---|---|
| tolerated phase error | 50 ms | below this we do nothing |
| minimum interval between corrections | 250 ms | rate limit on seeks |
| correction mechanism | `PlaybackController::seek` from controller/timer thread | never from the callback |

**We do not patch the audio callback.** The callback must stay allocation-free, lock-free and
bounded; Link callbacks arrive on Link's own thread with OS scheduling jitter and occasional bursts
after packet loss. Feeding that into a sample-locked clock trades a sub-frame offset for dropouts.
Corrections therefore happen outside the realtime path: measure phase error against Link's beat
timeline, and if |error| > 50 ms and the last seek was > 250 ms ago, seek to the corrected score tick.

User sees: playback is audibly "together" but not phase-locked. Tight percussion with a DAW may show a
flam of up to ~50 ms (about a 32nd at 120 BPM). We state 50 ms in the UI tooltip and do not claim
sample accuracy. This feature is for playing along, not for tracking a shared recording.

If corrections fire repeatedly (every 250 ms for several seconds), the session is unhealthy: we stop
correcting, freeze the multiplier, and show "Link sync degraded — check network".

## 5. Loops

The engine loop is a second-based range; the Link timeline is beats on a shared phase. They cannot be
reconciled: a loop wrap is invisible to peers and our phase would jump behind their beat grid on every
pass.

**Recommend: disable Link follow while a loop is active; keep tempo follow.** On loop-on we show
"Link position sync paused (loop active)" and stop publishing phase-relevant starts. On loop-off we
resume and perform exactly one alignment seek.

Rejected: ignoring loops in Link mode (peers and we drift apart at every wrap, and our bar count no
longer means anything), and translating loops to a beat range (engine has no beat-range loop and the
wrap points would still be invisible to peers).

User sees: the loop button keeps working normally, but with a loop engaged other peers will not follow
our position and we will not chase theirs; the loop itself is unaffected.

## 6. Failure modes

| Symptom | Cause | Our behaviour | User sees |
|---|---|---|---|
| 0 peers forever | multicast blocked (enterprise/guest Wi-Fi, VPN, Docker bridge) | keep trying, never error | "Link: 0 peers" + hint to check network |
| Windows first run | Defender firewall prompt for inbound UDP | session starts only after allow | prompt; if denied, 0 peers and the same hint |
| macOS 15+ | local-network permission; multicast needs the multicast entitlement in signed builds | unsigned dev build may silently see nothing | permission dialog on first use; "0 peers" if denied |
| no peers at all | nobody else in session | fully local, no behaviour change | transport unchanged |
| tempo drifts over a long session | sustained packet loss; Link holds the last tempo | peer count + staleness flag; manual "Re-sync" | BPM slowly diverges from peers after minutes |
| phase corrections every 250 ms | bad Wi-Fi, loaded machine | freeze multiplier, stop correcting | "Link sync degraded" banner |

Never block transport or editing on Link health. Link failure must degrade to a plain local MuseScore.

The peer count is the only health signal Link exposes; we surface it in the status bar next to the
tempo. Staleness is inferred (no tempo update for 10 s while peers > 0), not reported by the library.

## 7. Scope

**Phase 1 — transport and tempo sync.** Join/leave, tempo publish + follow via `setTempoMultiplier`,
`isPlaying` publish/follow, phase alignment with the thresholds above, peer count, failure handling.
No new module registration beyond vendoring `thirdparty/link`; hooks live in `PlaybackController` and
the transport actions already registered by the bridge patch (`play-start`, `stop`,
`playback-set-tempo-multiplier`). Acceptance: two machines on one LAN, same score, play/stop and tempo
follow within 50 ms phase and one tempo step.

**Phase 2 — Link Audio (out of scope for now).** Streaming stems: 16-bit PCM, one sink per stem,
resampling per peer. This is a DAW-collaboration feature — sharing audio tracks with Live, Bitwig,
VCV — and not a notation feature. MuseScore's value in a session is the score, its tempo map and its
transport; a notation app that streams 16-bit stems competes with DAWs on their terms and inherits
their latency, buffer and device-selection problems.

Recommendation: do not start phase 2 until phase 1 has shipped to users and somebody asks for audio.
If it ever happens it is a separate optional module behind a build flag, never a core requirement, and
it does not change the phase-1 transport contract.

User sees: phase 1 is a checkbox and a tempo field that says "(Link)". Phase 2 does not exist.

## Phase 2 — Link Audio spike (1–2 weeks)

Sink-only, one-way: MuseScore announces an outgoing audio channel. The spike does **not** implement
incoming `LinkAudioSource` peer resampling — we publish, we do not pull.

All API notes below are verified against our vendored `thirdparty/link` (`Link-4.1.1`, `5ba907a`).

- **Data path.** The render callback converts float→interleaved `int16_t`
  (`ableton::util::floatToInt16` from `include/ableton/util/FloatIntConversion.hpp`) and calls
  `commit()` itself. `commit()` is documented realtime-safe, so the earlier "SPSC hand-off to a Link
  thread" plan is **not required** for the spike; keep the ring buffer only if measurement shows
  conversion cost matters. `LinkAudioSink::BufferHandle` is realtime-safe but not thread-safe.
- **Beat alignment.** `commit(const SessionState&, double beatsAtBufferBegin, double quantum,
  size_t numFrames, size_t numChannels, uint32_t sampleRate)` carries the beat position at buffer start,
  taken from session state, so peers can align audio to the beat timeline. Frames, channels and sample
  rate are per-buffer arguments, not constructor state.
- **Beat offset is one buffer unless compensated.** Verify whether `Mixer::playbackPosition()` reads
  pre- or post-buffer-advance and compensate either way; otherwise every `commit()` carries a beat
  offset of one buffer (5.8–23 ms at typical sizes) and peers hear constant lag.
- **Host timestamp from Link.** Use `link.clock().micros()`, not `steady_clock`, for the host time the
  sink expects; a foreign clock drifts against peer timelines.
- **Register the tap once.** Install the output tap at engine startup and gate it with
  `std::atomic<bool>`; reassigning the `std::function` from the UI thread while the audio thread
  invokes it is a data race, not a cheap toggle.
- **Interleaved before `commit()`.** Confirm `outBuffer` is interleaved; planar data handed to a sink
  expecting interleaved 16-bit frames produces noise, not silence.
- **Header consistency (IWYU).** `LINK_AUDIO` is defined only in `include/ableton/LinkAudio.hpp`, not in
  `include/ableton/Link.hpp`. If Link Audio is enabled anywhere in the binary, every translation unit
  that includes `ableton/Link.hpp` must include `ableton/LinkAudio.hpp` instead, so `LINK_AUDIO` and the
  class layouts agree across the whole binary. A mixed include set is an ODR/layout hazard, not a style
  preference.
- **Gate the work.** Call `link.enableLinkAudio(true)` alongside `link.enable(true)` so peers discover the
  channel. Inside the callback take a `BufferHandle` and check it before converting: when no peer is
  subscribed, or `numFrames * numChannels > maxNumSamples`, the handle is falsy and no conversion happens.
- **Oversize `maxNumSamples`.** Construct with a large bound (e.g. 8192), not the active block size,
  because frames/channels arrive per `commit()`; this lets users change the hardware buffer size without
  recreating the sink. Wasted memory is trivial; a sink recreated mid-session is not.
- **Teardown order on 4.1.1.** Destroy the sink and call `enableLinkAudio(false)` before destroying the
  `LinkAudio` object during audio-engine shutdown. The destruction-while-channels-change crash is only
  fixed in 5.0b3, which we are not taking.
- **Monitoring.** Mute MuseScore's direct hardware output while streaming, otherwise the user hears the
  part twice; monitor through the DAW.
- **Non-goals for the spike.** Per-stem channels, incoming audio, resampling, scrub/arrangement sync,
  Windows/Linux parity. Arrangement Mode does not exist in 4.1.1 (first tag with it is `Link-5.0b1`), so
  it stays out of scope.

User sees: nothing until the spike lands; if it ships, an opt-in outgoing channel and a muted local
monitor.

## Decision summary

| # | Decision | User-visible consequence |
|---|---|---|
| 1 | Link BPM = score BPM at playhead; multiplier scales the rest | tempo field read-only, shows effective BPM; markings keep relative shape |
| 2 | quantum = constant meter numerator (≤ 12), else 4 | bar-aligned only in constant meter; one warning otherwise |
| 3 | local transport leads; follow is opt-in; count-in is local | peer play/stop affects followers; count-in may join one beat late |
| 4 | 50 ms tolerance, 250 ms seek rate limit, never touch the callback | "together" not "locked"; up to ~50 ms flam |
| 5 | loop active = position sync paused, tempo still follows | loop works locally; peers do not follow position |
| 6 | degrade, never block; peer count + staleness in status bar | Link failure leaves a normal local app |
| 7 | phase 1 transport/tempo only; audio streaming is DAW work | no audio sharing; score stays the product |

### Beat mapping: host time, not score position (verified against Live 13 Beta, 2026-12-10)

`LinkAudioSink::commit` needs `beatsAtBufferBegin` on the **Link clock**. The first
implementation derived it by subtracting `secondsAtBufferBegin` (the score position) from
`link.clock().micros()`, which produced beats like `-504718`; Live listed the peer but
showed *Dropouts / 0.00 ms buffered* and no audio. The mapping must instead assume the
buffer began one buffer-duration ago:

```cpp
bufferBegin  = now - microseconds(numFrames * 1e6 / sampleRate);
beatsAtBuffer = state.beatAtTime(bufferBegin, quantum);
```

After the fix: beats are sane (`13.84`), commits accumulate (`500+` within seconds) and
Live streams the master bus. Ear-confirmed by the owner.

Practical Live settings that worked: Link Audio **On**, latency around **205 ms**,
peer `MuseScore` listed in the Link Audio panel; `Sync to Incoming Audio` left **Off** for
the sink-only spike.
