#!/usr/bin/env python3
"""Check Life seed RLE patterns before adding them to life_gallery.c.

Simulates each pattern with Conway's rules on a torus (the same wrap the renderer uses)
and reports population range, bounding box, and the period it settles into.

usage: life_check.py [grid_size] [generations]
"""
import sys

GRID = int(sys.argv[1]) if len(sys.argv) > 1 else 96
GENS = int(sys.argv[2]) if len(sys.argv) > 2 else 400


def parse_rle(rle):
    cells, x, y, run = set(), 0, 0, 0
    for ch in rle:
        if ch.isdigit():
            run = run * 10 + int(ch)
        elif ch in "bo":
            count = run or 1
            if ch == "o":
                cells.update((x + i, y) for i in range(count))
            x += count
            run = 0
        elif ch == "$":
            y += run or 1
            x = 0
            run = 0
        elif ch == "!":
            break
    return cells


def step(cells):
    counts = {}
    for (x, y) in cells:
        for dy in (-1, 0, 1):
            for dx in (-1, 0, 1):
                if dx or dy:
                    key = ((x + dx) % GRID, (y + dy) % GRID)
                    counts[key] = counts.get(key, 0) + 1
    nxt = set()
    for cell, n in counts.items():
        if n == 3 or (n == 2 and cell in cells):
            nxt.add(cell)
    return nxt


def check(name, rle):
    start = parse_rle(rle)
    ox = (GRID - (max(x for x, _ in start) + 1)) // 2
    oy = (GRID - (max(y for _, y in start) + 1)) // 2
    cells = {((x + ox) % GRID, (y + oy) % GRID) for x, y in start}
    seen = {frozenset(cells): 0}
    pops = [len(cells)]
    period = None
    for g in range(1, GENS + 1):
        cells = step(cells)
        pops.append(len(cells))
        key = frozenset(cells)
        if not cells:
            return dict(name=name, status="dies", gen=g, cells=len(start))
        if key in seen:
            period = g - seen[key]
            break
        seen[key] = g
    if cells:
        xs = [x for x, _ in cells]
        ys = [y for _, y in cells]
        bbox = (max(xs) - min(xs) + 1, max(ys) - min(ys) + 1)
    else:
        bbox = (0, 0)
    status = f"period {period}" if period else f"alive after {GENS} gens"
    return dict(name=name, status=status, cells=len(start), start_pop=pops[0],
                peak=max(pops), final_pop=pops[-1], bbox=bbox, gens=len(pops) - 1)


CANDIDATES = {
    "Pulsar": "2b3o3b3o2b2$3bo3bo3bo$3bo3bo3bo$2b3o3b3o2b2$2b3o3b3o2b2$3bo3bo3bo$3bo3bo3bo$2b3o3b3o!",
    "Pentadecathlon": "10o!",
    "Lightweight spaceship": "bo2bo$o4b$o3bo$4o!",
    "R-pentomino": "b2o$2ob$bo!",
    "Acorn": "bo5b$3bo$2o2b3o!",
    "Diehard": "6bo$2o$bo3b3o!",
    "Toad": "b3o$3o!",
    "Beacon": "2o$2o$2b2o$2b2o!",
    "Glider": "bo$2bo$3o!",
    "Blinker": "3o!",
}

if __name__ == "__main__":
    for name, rle in CANDIDATES.items():
        r = check(name, rle)
        print(f"{name:22s} {r}")
