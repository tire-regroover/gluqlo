# v1.3.0

The Life library grows to 579 kinds and learns to finish its stories; two new
retro homages move in — Pipe Dream and Pelham 1-2-3.

## Life — 579 kinds, told to the end
- 300 more verified Conway patterns plus 152 tiled high-res copies (tile-safe
  only), on top of the earlier 97–126 batch: **579 kinds** in all.
- Tiled seed copies render on the fine rule-kind grid — same high resolution
  as the old tiled kinds.
- Scene durations follow the pattern, not a fixed clock: oscillator runs are
  measured from their periods (2 cycles + margin), fast patterns bow out at
  an 8 s floor, slow ones peak at a 90 s cap. No peak is ever missed.
- Ink-centered placement keeps every pattern properly framed.
- Family weights: the schedule picks a family by weight, then a kind — Life
  stays a rare treat (~5%) no matter how big its library grows.

## Retro — two new homages
- **Kind 12, "Pipe Dream"**: the Assembly Line / LucasArts plumbing puzzle,
  played to a win. Procedural path from the seed, a randomized piece queue
  (~80% correct, ~20% wrong for tension), honest AI placement — a solvable
  level every play. No narration; the game speaks for itself.
- **Kind 11, "Pelham 1-2-3"**: Factorio rail logistics × the 1974 film. A
  dense urban canyon — 40+ towers with lit window grids lining the track
  under a midnight tunnel sky, concrete platform, canopy, signals, rigid
  train with cab cuts. The dispatch date draws proper UTF-8 French.

## Clock and CLI
- Apply flashes green on success (~350 ms fade).
- Bare effect lists: `gluqlo retro:12` means `-effect retro:12`; a bare
  `list` lists the effects. Help text clarified (`-info`, `-effect list`,
  AM/PM default).
- `-new` / `-unreleased` include the Life library.

**Full Changelog**: https://github.com/tire-regroover/gluqlo/compare/v1.2.9...v1.3.0