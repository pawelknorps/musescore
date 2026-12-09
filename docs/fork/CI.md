# Fork CI

Continuous integration for the MuseScore fork (base 4.7.8). Three workflows live
in `.github/workflows/`:

| Workflow | Trigger | What it does |
|---|---|---|
| `build.yml` | push to `ci/build` / `fork/experimental`, PRs touching build inputs, manual | Matrix build: `macos-14` (arm64) and `ubuntu-22.04` (x86_64). Ninja, `MuseScoreStudio` target, `MUSE_MODULE_NETWORK_WEBSOCKET=ON`, uploads an app artifact. |
| `checks.yml` | PRs, pushes, manual | Configure only (no compile) + `ctest -N` discovery sanity. Separate placeholder job for the MIDI regression harness. |
| `pr.yml` | `pull_request` | Requires an `Upstream-PR:` or `Source:` trailer in at least one commit (label `ci:skip-trailer` bypasses). |

## Qt strategy

Both runners use `jurplel/install-qt-action` with Qt 6.11.0. Reason: the fork needs
Qt 6.11, and `ubuntu-22.04` distro packages only provide Qt 5.15/6.2, so the distro
Qt is not an option on Linux. Using aqt on both platforms keeps one Qt version and
one set of build bugs instead of two. `qtwebsockets` is installed explicitly because
`MUSE_MODULE_NETWORK_WEBSOCKET=ON` needs it.

## Reproduce locally

CI starts from a clean tree; our daily driver is the local Ninja dir (`build/ninja`),
which CI never uses. To mirror CI:

```bash
git submodule update --init --recursive thirdparty/link   # Link 4.1.1 is a new submodule
cmake -S . -B build/ci -G Ninja \
  -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DMUSE_MODULE_NETWORK_WEBSOCKET=ON \
  -DCMAKE_C_COMPILER_LAUNCHER=ccache \
  -DCMAKE_CXX_COMPILER_LAUNCHER=ccache
cmake --build build/ci --target MuseScoreStudio --parallel
```

Fast check without compiling:

```bash
cmake -S . -B build/ci-check -G Ninja -DMUSE_MODULE_NETWORK_WEBSOCKET=ON -DMUE_BUILD_UNIT_TESTS=ON
ctest --test-dir build/ci-check -N
```

## Caches

- **ccache** (`hendrikmuhs/ccache-action`), keyed per runner OS.
- **CMake build dir** (`build/ci`), keyed on the `CMakeLists.txt` hash **and** the
  `thirdparty/link` submodule SHA, so a Link bump invalidates it. Cache key:
  `<runner>-cmake-<link-sha>-<cmake-hash>`, with restore fallbacks.

## Known long poles

- **Link compile**: `thirdparty/link` (Ableton Link 4.1.1) is built from source as a
  submodule; if it is not initialised, configure fails fast (both build and checks
  workflows assert `thirdparty/link/CMakeLists.txt` exists).
- **Qt download**: aqt fetches ~1.5-2 GB per job on a cold cache. That plus MuseScore's
  own translation/ressources steps dominate wall-clock time, not the C++ compile.
- **Build time**: 60-90 min typical cold, hence `timeout-minutes: 180`. Warm ccache
  gets this under ~30 min.
- **Artifact packaging**: macOS needs `ditto` to keep the `.app` bundle intact; Linux
  tars the `mscore` binary out of `src/app`.

## Signing and notarisation: not available yet

Release signing requires an **Apple Developer ID certificate** (`.p12`) plus
**notarisation credentials** (Apple ID / app-specific password, or an App Store
Connect API key) stored as GitHub repository secrets. **We do not have these yet.**
CI artifacts are therefore unsigned and unnotarised: macOS Gatekeeper will block the
downloaded `.app` until the user removes the quarantine attribute
(`xattr -dr com.apple.quarantine ...`). Do not treat these artifacts as release
builds. Once the credentials exist, add a signing/notarisation step mirroring
`buildscripts/ci/macos/` from upstream.

## MIDI regression harness

The out-of-tree harness at `/Users/pawelknorps/Code/musescore-regression-harness`
has no public remote, so CI cannot clone it. `checks.yml` carries a
`workflow_dispatch`-gated placeholder with a TODO; it fails loudly rather than
pretending to run. Enable it once a public URL exists.
