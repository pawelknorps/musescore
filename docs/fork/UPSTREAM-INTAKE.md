# Upstream intake rules

Applies to any code taken from `musescore/MuseScore` PRs or from third-party forks.

## Provenance

- One commit per source. Never squash two upstream PRs into one commit.
- Commit message: `Port upstream #<N>: <their title>` (or `Port <owner/repo>@<sha>: <summary>`).
- Trailers: `Upstream-PR: <url>` and, for forks, `Source: <repo>@<sha>`.
- Keep original copyright headers; add nothing to upstream files that would obscure authorship.

## Acceptance gate

1. The change is relevant to the charter (realtime capture, live feedback, MIDI fidelity, control
   surface). "Nice to have" notation/UI work is out.
2. `git cherry-pick` applies with at most ~30 lines of conflict, or the patch is self-contained
   enough to apply by hand in one sitting. Bigger conflict = defer, do not force.
3. It does not silently drag in a refactor, rename, or dependency from the source fork.
4. It does not touch our hot files (`ARCHITECTURE.md`) unless the PR genuinely requires it — if it
   does, stop and record the decision before resolving.
5. The branch builds (`MuseScoreStudio` target) after the pick. A pick that breaks the build and
   cannot be fixed locally is reverted, not left half-applied.
6. Manual smoke test for anything user-visible: record a few notes, play back, export MIDI, reopen.

## Review notes on upstream habits

- Upstream closes contributor PRs for *process* reasons fast: missing CLA label, unchecked PR
  template, unrelated files (a `docs/plan/*.md` attachment is enough), undisclosed AI assistance.
  When we eventually send something upstream, use the literal template, sign the CLA, and keep the
  diff minimal.
- Community PRE attempts were rejected on architecture grounds, not quality. Do not resubmit
  piano-roll work upstream without an agreed design.
