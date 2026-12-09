# Bridge server — implementation findings (WIP)

Branch: `fork/bridge-server`, based on `fork/experimental` @ `b1d95702b1`.
Last verified build: `cmake --build build/ninja --target MuseScoreStudio` — green.
Runtime end-to-end test **not run** (stopped before the GUI client test).

Build configuration note: `MUSE_MODULE_NETWORK_WEBSOCKET` is **OFF by default** in
`src/framework/cmake/MuseDeclareOptions.cmake`, so `websocketserverapi.cpp` is normally not
compiled. The build in `build/ninja` was reconfigured with
`cmake -S . -B build/ninja -DMUSE_MODULE_NETWORK_WEBSOCKET=ON`. This is a cache setting,
not a repo change; a fresh build needs the flag (or the repo default changed) or the bridge
compiles out entirely (`MUE_BUILD_BRIDGE_SERVER` guard).

## Commits

| commit | contents |
|---|---|
| `8c2e434739` | `liveNotesChanged` on `INotationMidiInput` |
| `8bee950802` | `bridgescorewriter.{h,cpp}` |
| `4f026b3622` | WebSocket server skeleton, state publisher, dispatch, registration |

Every commit builds. `git status` clean except the pre-existing untracked `docs/plan/`
(not created by this work).

## Line counts

Commit `8c2e434739` (modified, +lines):
- `src/notation/inotationmidiinput.h` +8
- `src/notation/internal/notationmidiinput.h` +4
- `src/notation/internal/notationmidiinput.cpp` +29

Commit `8bee950802` (new):
- `src/notation/internal/bridgescorewriter.h` 47
- `src/notation/internal/bridgescorewriter.cpp` 178
- `src/notation/CMakeLists.txt` +8 (writer subset; extended in the next commit)

Commit `4f026b3622`:
- `src/notation/internal/bridgeserver.h` 102 (new)
- `src/notation/internal/bridgeserver.cpp` 460 (new)
- `src/notation/internal/bridgestatepublisher.h` 62 (new)
- `src/notation/internal/bridgestatepublisher.cpp` 106 (new)
- `src/framework/network/api/websocketserverapi.h` +16
- `src/framework/network/api/websocketserverapi.cpp` +61
- `src/notation/CMakeLists.txt` +5
- `src/notation/notationmodule.h` +3
- `src/notation/notationmodule.cpp` +24/−1

## What is implemented

1. **`liveNotesChanged`** — `INotationMidiInput::LiveNote {int pitch; int velocity;
   uint64_t trackId; bool on;}` and
   `muse::async::Channel<std::vector<LiveNote>> liveNotesChanged()`. Emitted on note-on in
   `NotationMidiInput::doProcessEvents()` (before `notesReceived`) and on note-off in
   `releasePlayingNotes()` (before preview `Note*` are deleted). Velocity is the captured
   MIDI velocity; `trackId` is `part()->id().toUint64()`, matching the highlight
   `ActiveNoteInfo::trackId` convention. No other files needed changes (no stubs/mocks
   implement `INotationMidiInput`).
2. **Server** — `BridgeServer` owns `WebSocketServerApi`, binds 127.0.0.1 via the API's
   `listen` (already LocalHost), default port 8766 (`MUSESCORE_BRIDGE_PORT` env), token
   generated per start, written 0600 to `globalConfiguration()->appConfigPath()/bridge-token`
   (`MUSESCORE_BRIDGE_TOKEN`, `MUSESCORE_BRIDGE_TOKEN_FILE` override). `hello` validates
   token and `Origin`, echoes `id`, replies `{app, version, protocol:"0"}` then sends the
   score dump. Unknown types are ignored after auth. `score.get` re-dumps.
3. **State publisher** — subscribes to `IPlaybackController::currentPlaybackPositionChanged`
   (throttled to 33 ms ≈ 30 Hz) and `isPlayingChanged`; emits `position`
   `{ms,tick,bar,beat,playing}` and `transport` `{playing,loopFromMs,loopToMs,speed}`.
4. **Dispatch** — `transport.play` → `play-start`; `transport.stop` → `stop` (pause);
   `transport.seek` via notation playback tick + `seekElement`/`seekBeat`, clamped to
   `[0, totalPlayTime]`, replies with a `position`; `transport.loop` sets
   `INotationPlayback::addLoopBoundary` + `setLoopBoundariesEnabled` (or dispatches
   `loop-off` when both bounds are null) and broadcasts `transport` without starting
   playback; `transport.speed` → `playback-set-tempo-multiplier`;
   `metronome.set` compares `actionChecked("metronome")` and dispatches the `metronome`
   toggle; `mixer.set` maps `trackId` → staff index and dispatches
   `playback-set-instrument-mix`.
5. **Score dump** — `BridgeScoreWriter::write()` returns `division`, `tempoMap`,
   `measures`, `tracks`, `notes`; server frames it per 50k notes and adds
   `chunk`/`chunks`/`totalNotes` only when chunking.

## Compiles vs unverified at runtime

Compiles: everything above (full app target links). Not verified at runtime: listening,
handshake, score framing, seek clamp, transport/position events, loop, mixer, metronome,
liveNote delivery, and Qt object lifetime under the real event loop. No GUI process was
started and no Python client was run.

## Blockers / mismatches against BRIDGE-PROTOCOL.md

1. **`WebSocketServerApi` was QML-only.** It exposed only `QJSValue` callbacks and no way to
   inspect the socket, so the bridge could not be written without either embedding a
   QJSEngine and JS trampolines or extending it. Added C++ overloads
   (`std::function` connect/message callbacks) plus `origin()`, `isListening()`, `port()`,
   `close()`. Also required a real `IApiEngine` (`JsApiEngine` + `QJSEngine` member), because
   `ApiObject` dereferences `engine->iocContext()` in its constructor.
2. **Origin cannot be checked at handshake.** `QWebSocketServer::originAuthenticationRequired`
   is not exposed by `WebSocketServerApi`; `origin()` is read after the socket exists and the
   check happens on the first `hello`. A browser page gets a TCP/WS connection before being
   rejected. To truly gate at handshake either extend the API to expose the server/handshake
   or accept this (token still blocks all frames).
3. **`transport.seek` has no public tick-seek API.** `PlaybackController::seek` /
   `seekRawTick` are private and absent from `IPlaybackController`. Implemented with
   `INotationPlayback::secToPlayedTick` + `Score::tick2segmentMM` + `seekElement` (falls back
   to `beat()` + `seekBeat`). Consequence: the landing position is the nearest ChordRest
   segment, not the exact requested millisecond; the reply reports the requested clamped
   ms/tick, not the controller's post-seek tick. An `IPlaybackController::seekToTick()` would
   make this exact.
4. **Loop actions do not take bounds.** `loop-selection` requires an existing range
   selection and `loop-off` clears; neither accepts `fromMs`/`toMs`. Used
   `INotationPlayback::addLoopBoundary(LoopIn/LoopOut, ticks)` +
   `setLoopBoundariesEnabled(true)` for setting, `loop-off` action for clearing. Loop
   boundaries in `INotationPlayback` are raw ticks; conversion used `secToPlayedTick`
   (repeats ignored, same as the rest of the bridge).
5. **Metronome action is a toggle, not a setter.** `metronome` flips state; implemented as
   read `actionChecked("metronome")`, dispatch only on mismatch.
6. **Mixer action shape differs from the protocol.** `playback-set-instrument-mix` takes
   `QVariantMap{staff, mute, solo, volumeDb}`, not `{trackId, volume 0.0–1.0}`. The server maps
   part id → staff index by scanning `Score::staff(i)->part()`, and converts
   `volume` → `20*log10(v)` clamped to `[-60, 12]` dB.
7. **`liveNote` is missing `staff`.** The protocol lists `staff`; the pinned `LiveNote`
   struct (from the task) carries only pitch/velocity/trackId/on, so `liveNote` frames omit
   `staff`. Adding `staff` to `LiveNote` (available as `note->staffIdx()` at both emit sites)
   is a one-field change if wanted.
8. **Score `velocity` is approximate.** Engraving `Note` has no playback velocity; used
   `userVelocity()` when in 1..127, else 80 (the MPE default). Dynamic-based velocity is not
   reproduced.
9. **`hand` is heuristic.** No engraving API marks a piano hand. Used "part has ≥2 staves and
   `instrumentId` contains `piano`" → staff 0 right, staff 1 left, null otherwise. Harp/organ
   grand staves are `null` (organ arguably should be piano-like). A proper criterion needs a
   piano/grand-staff flag from engraving.
10. **Chunking is frame-level only.** `BridgeScoreWriter::write()` walks the whole score on
    the UI/calling thread and materialises all note objects before splitting into 50k frames.
    The protocol asks that the dump not block the UI; this satisfies framing but not
    background computation. A worker-thread/queued dump is still needed for very large
    scores.
11. **`transport.loop` null semantics.** `fromMs`/`toMs` null clears the loop; missing keys
    are treated the same (null). Protocol says "fromMs, toMs or null to clear", so this
    matches, but a partially specified pair is also cleared.
12. **No `MUSESCORE_BRIDGE_PORT` in the protocol doc.** Port configurability was a task
    requirement, implemented as env var only (no settings UI).
13. **`startMs` uses `TempoMap::tick2time` directly** (raw ticks, pauses included at the
    queried tick), which ignores repeats. Matches "computed from the current tempo map", but
    differs from `RepeatList`-aware playback time if the score has repeats.

## Where the server is initialised and why

`NotationModule::onInit(..., RunMode::GuiApp)` creates and starts `BridgeServer`
(`src/notation/notationmodule.cpp`). Why there: it is the first module-level point where the
app IoC context exists, so `IPlaybackController` resolves, and `IGlobalContext` gives
`currentNotation()` → `midiInput()` (the MIDI input is per notation, created by `Notation`).
`onDeinit` tears it down. The alternative (`appshell`) has the context too, but would need a
new module dependency on notation/playback and a notification path to the current notation;
the notation module already owns both. Downside: all notation builds with WebSockets enabled
get the server, including `ConsoleApp` if the `GuiApp` guard were dropped; the guard keeps
converters clean.

## Exact next steps (in order)

1. Start the built app (`build/ninja/src/app/mscore.app/Contents/MacOS/mscore`), read
   `~/Library/Application Support/MuseScore/.../bridge-token` (or
   `MUSESCORE_BRIDGE_TOKEN_FILE`), connect a Python `websockets` client to
   `ws://127.0.0.1:8766`, send `hello` and confirm `hello` + `score`; then `score.get`,
   `transport.play`, `transport.seek`, and record the exact frames. Fix whatever framing /
   lifetime issue appears (expect the `JsApiEngine`/`QJSEngine` and `WebSocketServerApi`
   ownership to be the first suspects, plus `origin`).
2. If the handshake works, verify `transport.loop` does not start playback and that
   `position` arrives while playing (~30 Hz) and once on seek.
3. Decide on `liveNote.staff`: add `staff` to `LiveNote` and emit it (2 emit sites).
4. If exact seek is required, add a tick-seek to `IPlaybackController` and use it instead of
   `seekElement`; this is a playback-layer change, not a bridge change.
5. Replace the piano hand heuristic with an engraving-level grand-staff/piano check.
6. Move the score dump off the UI thread or document the limitation for large scores.
7. Consider making `MUSE_MODULE_NETWORK_WEBSOCKET` ON in the repo default, or documenting
   the required `-D` flag, otherwise the bridge silently does not exist.

## Flappix action ids

Reached and used: `play-start`, `stop`, `playback-set-tempo-multiplier`,
`playback-set-instrument-mix`, `loop-off`, `metronome`, `loop-selection` (not used when
bounds were supplied). Could not be reached for `transport.seek` (no seek action) and for
setting a loop with explicit bounds (`loop-selection` needs a range selection), so
`INotationPlayback` methods (`secToPlayedTick`, `beat`, `seekElement`/`seekBeat` via
`IPlaybackController`, `addLoopBoundary`, `setLoopBoundariesEnabled`) were used as the
fallback allowed by the task.

## Judgement: notation vs appshell

Notation module is workable and minimal for the state/MIDI plumbing, but the server itself is
an application-level concern (one per process, started with the app, uses the global current
notation). `NotationModule` also has no per-context `onInit` distinction beyond the run-mode
guard, and it gave a single natural `IGlobalContext`/`IPlaybackController` resolution point
without new module deps. If the bridge grows (plugin-like lifecycle, port settings, enable
toggle), moving `BridgeServer` to `appshell` (or a small dedicated module that depends on
notation + playback) is cleaner; the score writer and state publisher can stay where they
are. As written, the notation placement costs nothing and keeps the diff out of appshell.

## Runtime verification (2026-12-09, after the handshake fix)

First live run failed: the client connected (`onNewConnection` logged) but no frame was ever
delivered. **Cause:** `BridgeServer::handleHello()` installed the per-connection message callback
after authenticating — so the first `hello` frame was never delivered and the callback that would
deliver it was never installed. **Fix:** register `m_server->onMessage(clientId, ...)` in
`onNewConnection()`, before the client speaks (`a8f798fca5`).

Verified against the built app, real `HOME`, token from `~/Library/Preferences/bridge-token`:

```
HELLO:   {"type":"hello","app":"MuseScore Studio","version":"4.7.8","protocol":"0","id":1}
SCORE:   keys=[division, measures, notes, tempoMap, tracks] division=480 notes=6
         tempoMap=[{startTick:0,bpm:120}] tracks=[{trackId:1,name:"Bass Clarinet",staffs:[0]}]
         measures=32
PLAY:    position {ms:2500,tick:2400,bar:2,beat:1,playing:true}
SEEK:    transport.seek ms=2000 -> position {ms:2000,tick:1920,bar:2,beat:1,id:4,playing:true}
STOP:    transport {playing:false,loopFromMs:null,loopToMs:null,speed:1}
COUNTS:  hello 1, score 2, transport 2, position 3
```

`MuseSampler successfully inited` in the same run — the earlier `InstrumentMapMissing` was caused by
launching with a fake `HOME`, not by the fork (MuseSounds live on an external drive and the sampler
config points there).

Still unverified at runtime: `loop` not starting playback, `metronome.set`, `mixer.set`, `liveNote`
delivery, and the chunked-dump path on a large score.

### Second live run (merged `fork/experimental`, 4.7.8 + 161 files)

```
loop   {loopFromMs:0, loopToMs:4000, playing:false, speed:1}   <- setting a loop does NOT play
metronome.set / mixer.set                                      <- no error frames
play   position {ms:0,tick:0,bar:1,beat:1,playing:false}       <- see note below
speed  {loopFromMs:0, loopToMs:8000, playing:true, speed:0.5}  <- see note below
stop   {playing:false, speed:0.5}
```

Two behaviours to document rather than "fix":
- the first `position` after `transport.play` can still carry `playing:false` (it is emitted before the
  transport state flips); clients must treat `transport` as the authority for play/stop.
- loop bounds are reported in milliseconds and are re-derived at the current speed, so a loop set as
  0–4000 ms is reported as 0–8000 ms after `transport.speed 0.5`. That is time-domain correct but
  surprising; clients should echo the server's values instead of their own.

Still unverified: `liveNote` delivery (needs real MIDI input or a virtual port) and the chunked dump
path (>50k notes).
