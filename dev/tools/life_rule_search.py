#!/usr/bin/env python3
"""Search Birth/Survive rules for ones that stay alive at moderate density.

Each candidate is run from a fixed random soup on a torus. A rule is kept when it
neither dies out nor fills the grid, and its population keeps changing, so the
pattern stays visibly alive. Results are written to dev/captures/life_rule_search.txt.

usage: life_rule_search.py [samples]
"""
import os
import random
import sys

N = 48
GENS = 240
SAMPLES = int(sys.argv[1]) if len(sys.argv) > 1 else 1500
SEED = int(sys.argv[2]) if len(sys.argv) > 2 else 7
KEEP = 120
OUT = os.path.join(os.path.dirname(__file__), "..", "captures", "life_rule_search.txt")


def step(cells, birth, surv):
    counts = {}
    for x, y in cells:
        for dy in (-1, 0, 1):
            for dx in (-1, 0, 1):
                if dx or dy:
                    key = ((x + dx) % N, (y + dy) % N)
                    counts[key] = counts.get(key, 0) + 1
    out = set()
    for cell, n in counts.items():
        if (cell in cells and (surv >> n) & 1) or (cell not in cells and (birth >> n) & 1):
            out.add(cell)
    return out


def evaluate(birth, surv):
    rnd = random.Random(1)
    cells = {(x, y) for x in range(N) for y in range(N) if rnd.random() < 0.35}
    pops = []
    for _ in range(GENS):
        cells = step(cells, birth, surv)
        pops.append(len(cells))
        if not cells:
            return None
    tail = pops[-80:]
    density = (sum(tail) / len(tail)) / (N * N)
    swing = max(tail) - min(tail)
    return density, swing


def notation(mask, label):
    digits = "".join(str(i) for i in range(9) if (mask >> i) & 1)
    return f"{label}{digits}"


def main():
    rng = random.Random(SEED)
    found = []
    for _ in range(SAMPLES):
        birth = sum(1 << i for i in range(9) if rng.random() < 0.3)
        surv = sum(1 << i for i in range(9) if rng.random() < 0.4)
        if birth == 0:
            continue
        result = evaluate(birth, surv)
        if result is None:
            continue
        density, swing = result
        if 0.08 <= density <= 0.35 and swing >= 20:
            found.append((swing, density, birth, surv))
    found.sort(reverse=True)
    lines = [f"candidates kept: {len(found)} of {SAMPLES} sampled", ""]
    for swing, density, birth, surv in found[:KEEP]:
        lines.append(
            f"{notation(birth, 'B')}/{notation(surv, 'S')}  density {density:.2f}  swing {swing}  "
            f"birth 0x{birth:03X}  survive 0x{surv:03X}"
        )
    with open(OUT, "w", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")
    print("\n".join(lines[:12]))


if __name__ == "__main__":
    main()
