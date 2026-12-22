# Gluqlo L-Space — User's Guide and Technical Reference

This document is the complete reference for L-Space: what the program is, how to build and run it,
how it works, every effect and kind, how releases are made, and the change history.

**Conventions.** Commands are shown indented; options in `monospace`. Sections 5–10 are the effect
catalogue: every kind number is permanent (see §5). Tables between `<!-- ...:START -->` and
`<!-- ...:END -->` markers are generated from the source and the built program — edit the code, then
regenerate; do not edit them by hand. Everything else is maintained by hand with each change.

## Contents

1. [Overview](#1-overview)
2. [Building, installing and running](#2-building-installing-and-running)
3. [How it works](#3-how-it-works)
4. [Effect catalogue and scheduling](#4-effect-catalogue-and-scheduling)
<!-- COUNTS:START -->
5. [Demoscene (58 kinds) and fractals (56 kinds)](#5-demoscene)
6. [Conway's Game of Life (97 kinds)](#6-conways-game-of-life)
<!-- COUNTS:END -->
7. [Hill events and the stair walker](#7-hill-events-and-the-stair-walker)
8. [Rare sky events](#8-rare-sky-events)
9. [Battles and ships](#9-battles-and-ships)
10. [Atmosphere, foreground, long scene, world jump, alien weather and screen fade](#10-atmosphere-foreground-long-scene-world-jump-alien-weather-and-screen-fade)
11. [Season and weather](#11-season-and-weather)
12. [Typography and the clock](#12-typography-and-the-clock)
13. [Development](#13-development)
14. [Build, release and repository workflow](#14-build-release-and-repository-workflow)
15. [Change history](#15-change-history)
16. [Known issues and open items](#16-known-issues-and-open-items)

---

## 1. Overview

L-Space is a flip clock that sits inside a night landscape. Behind the clock, things happen: seasons
and weather change, rare events cross the sky, figures walk the hills, ships fight, demoscene effects
run, fractals and Conway's Game of Life play out, and leaves and blossoms fall.

![A rotating Menger sponge](assets/preview_menger.png)
*The Menger sponge (`demoscene:31`) at 4:05 PM.*

![The kaleidoscope](assets/preview_kaleidoscope.png)
*The kaleidoscope (`demoscene:18`) at 4:20 PM.*

![The ancient hollow tree](assets/preview_trees_hollow.png)
*The ancient hollow tree (`trees:7`) at 4:35 PM.*

![The moonlit oak](assets/preview_trees_moonoak.png)
*The moonlit oak (`trees:0`) at 4:50 PM.*

![Game of Life behind the cards](assets/preview.png)
*Game of Life: a tiled rule kind (kinds 86–96).*

![The date in Japanese](assets/preview_japanese.png)
*The date in Japanese (`LC_TIME=ja_JP.UTF-8`) over the procedural-fire effect, drawn with the script fallback.*

![The date in French](assets/preview_french.png)
*The date in French (`LC_TIME=fr_FR.UTF-8`) over the Maze rule (life:5), drawn with the bundled font.*

![The date in Tibetan, with the stair walker](assets/preview_tibetan_stairs.png)
*The date in Tibetan (`LC_TIME=bo_CN.UTF-8`) while the stair walker descends.*

![The retro cinematic: the hero talking to a villager](assets/preview_faery.png)
*The Amiga-RPG cinematic (`retro:2`): a roadside chat with a villager, framed as a game screen.*

![Gluqlo L-Space: the menu](assets/preview_menu.png)
*Space menu.*

### Lineage

L-Space is a fork of [Gluqlo](https://github.com/alexanderk23/gluqlo) by Alexander Kovalenko, an SDL
remake of the [Fliqlo screensaver](http://9031.com/goodies/#fliqlo), which descends from
[noflipqlo](https://github.com/bhm/noflipqlo) by Jacek Kuźniarski. The flip cards and flip animation
come from those projects; everything behind and around the cards is new in this branch. Not
affiliated with or endorsed by the upstream project.

### How L-Space is built

L-Space is directed and reviewed by tire-regroover, who designs the scenes, judges every capture and
decides what ships. The code is written with AI coding agents inside the editor — GitHub Copilot
driving Claude, Gemini, GPT, DeepSeek, Qwen and Brave, each taking its turn at the keyboard. The
workflow never varies: tire-regroover describes the scene, the agent writes and renders it offscreen,
and the captures are reviewed before anything is committed. The AI credits in
[README.md](README.md#credits-and-licence) carry the same list.