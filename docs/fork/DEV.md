# Dev environment

## Paths

- Source: `/Volumes/pawel_data/DEV2026/musescore test files/MuseScore` (quotes required)
- Build tree: `<source>/build/ninja` (Ninja, Release, ~7.5 GB, `compile_commands.json` present)
- Docs worktree: `/Volumes/pawel_data/DEV2026/muse-docs` (branch `docs/fork-guide`)

## Repository layout warning

Verified 2026-12-09 on `fork/linkaudio`:

- The compiled framework is `src/framework/` and it **is** tracked by the parent repo
  (`git ls-files src/framework` → 5770 files).
- `muse/` is an unreferenced legacy submodule (`.git/modules/muse_framework` exists, but
  `git ls-files muse` → 0). `build/ninja/build.ninja` references `src/framework/audio` 3354 times and
  `muse/framework/audio` zero times. Do not edit `muse/`; do not treat it as a source boundary.
- Pre-flight for any lane: run `git ls-files <path>` before editing. An untracked path means stop and
  report — edits there are invisible to the parent repo and vanish on checkout.

## Build

```bash
cd "/Volumes/pawel_data/DEV2026/musescore test files/MuseScore"
cmake --build build/ninja --target MuseScoreStudio
```

- The target is **`MuseScoreStudio`**; `MuseScore` does not exist and `mscore` is a phony alias.
- Incremental full build after a source change: a few minutes; clean tree: long.
- Output: `build/ninja/src/app/mscore.app/Contents/MacOS/mscore`

## Run

```bash
open build/ninja/src/app/mscore.app
```

Headless export check (same binary):

```bash
env HOME=/private/tmp/ms-home QT_QPA_PLATFORM=offscreen \
  build/ninja/src/app/mscore.app/Contents/MacOS/mscore -f -o /tmp/out.pdf input.mscz
```

## Smoke test for the fork's own features

1. Open a piano score, Play — keys light on the keyboard panel, per-instrument colours blend.
2. MIDI keyboard connected: record mode — audio previews sound; keyboard highlighting of live
   input is the current gap (see `ROADMAP.md` P1.2).
3. Export MIDI, reopen it, compare note counts/durations against the score.
4. Undo/redo after a realtime take.

## Git

- Branches: `midi-realtime-4.7` (fork head), `feat/piano-keyboard-playback` (port),
  `harvest/upstream-4.7.8` (upstream PR intake), `docs/fork-guide` (this worktree).
- Remotes: `origin`/`upstream` = musescore/MuseScore; pushing to
  `perotinus77/MuseScore-Realtime` requires authenticating as that account
  (`gh auth switch`) or collaborator access for `pawelknorps`.
- Worktrees are used so docs and harvest work never share an index.
