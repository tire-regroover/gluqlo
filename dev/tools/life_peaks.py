#!/usr/bin/env python3
"""Measure each embedded Life seed's population curve and find its peak.

Simulates every seed pattern (lib, lib2, lib3 + the older seed tables) under
B3/S23 on a torus for up to 1200 generations, recording the generation of
maximum population (the 'peak' — the bloom, the collision, the biggest
spread). Emits a per-kind peak-generation table so the scene duration can
guarantee the peak lands on screen.

usage: python3 dev/tools/life_peaks.py > dev/build/life_peaks.txt
"""
import re
import sys

TORUS = 200
MAXGEN = 1200


def parse(rle):
    cells, x, y, run = set(), 0, 0, 0
    for ch in rle:
        if ch.isdigit():
            run = run * 10 + int(ch)
        elif ch in "bo":
            n = run or 1
            if ch == "o":
                cells.update((x + i, y) for i in range(n))
            x += n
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
        for dx in (-1, 0, 1):
            for dy in (-1, 0, 1):
                if dx or dy:
                    k = ((x + dx) % TORUS, (y + dy) % TORUS)
                    counts[k] = counts.get(k, 0) + 1
    return {k for k, n in counts.items() if n == 3 or (n == 2 and k in cells)}


def main():
    src = open("src/life_gallery.c").read()
    tables = ["LIFE_SEEDS", "LIFE_LATE_SEEDS", "LIFE_B2S_SEEDS",
              "LIFE_MIRROR_SEEDS", "LIFE_LIB_SEEDS", "LIFE_LIB2_SEEDS",
              "LIFE_LIB3_SEEDS"]
    for table in tables:
        block = src.split(f"{table}[", 1)[1].split("};", 1)[0]
        for i, (name, w, h, gen_ms, rle) in enumerate(
                re.findall(r'\{"([^"]+)", (\d+), (\d+), (\d+), "([^"]+)"\}', block)):
            cells = parse(rle)
            cur = set(cells)
            peak_gen, peak_pop = 0, len(cur)
            for g in range(1, MAXGEN + 1):
                cur = step(cur)
                if not cur:
                    break
                if len(cur) > peak_pop:
                    peak_pop = len(cur)
                    peak_gen = g
            print(f"{table}\t{i}\t{name}\t{gen_ms}\t{peak_gen}\t{peak_pop}")


if __name__ == "__main__":
    main()