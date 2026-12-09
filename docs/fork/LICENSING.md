# Licensing and attribution

MuseScore Studio is **GPL-3.0-only**. The fork stays GPL-3.0-only.

## Compatibility of sources

| Source | Licence | Can we copy code? |
|---|---|---|
| musescore/MuseScore PRs | GPL-3.0-only (CLA applies upstream) | Yes — same licence, keep headers, add `Upstream-PR:` trailer |
| `pianomania-gg/composer` | GPLv3 (README + LICENSE.txt) | Yes — it is a GPLv3 fork of the same code |
| `flappix/MuseScore-mcp-fixes` | GPLv3 fork | Yes |
| `Celeste-fr/MS3-MS4playback-SSO` | **GPLv2** | **No.** GPLv2-only is incompatible with GPLv3. Reimplement techniques from its documentation; do not copy files |
| `caribeedu/cadenza` | MIT | Yes, with attribution (MIT notice preserved) |
| `tthaishanlu99/musescore-piano-practice` | unverified | Assume no until a licence file is found; design inspiration only |
| `Martchus/pianobooster-ng` | unverified | Same: read for design, do not copy |
| `Nytsai1029/MuseScore-EngraveImproved` | GPLv3 | Legal, but rejected on technical grounds (4.6.5 base, custom format) |

## Practical rules

- A borrowed file keeps its upstream copyright header untouched.
- New files written by us get the standard MuseScore Studio header (GPL-3.0-only, "MuseScore-Studio-CLA-applies"
  line is for upstream contributions; for fork-only files use plain GPL-3.0-only plus our copyright).
- Every borrowed change is traceable: `Upstream-PR:` / `Source:` trailers, and an entry in
  `HARVEST.md`.
- Never vendor a GPLv2 file into this tree, even temporarily.
- Binary redistribution: ship the corresponding source for the exact tag, as the composer fork does
  (GPL obligation). Keep release tags matching builds.
