#!/usr/bin/env python3
"""Choose a curated starting pattern for each Life rule kind.

Rule kinds 0-19 and 27-36 used to start from random soup. For each of them this
tries a list of candidate starts, in order of preference, on a torus under that
kind's own Birth/Survive rule. A candidate is kept when, after GENS generations:

  - it is still alive,
  - its population has not filled more than MAX_FILL of the grid, and
  - its population still changes, so the pattern is visibly moving.

The first candidate that passes is used. Structured shapes come before random
soup, so a kind only falls back to soup when no shape survives its rule.

Results are written as a C table to dev/captures/life_rule_starts.txt.

usage: life_rule_starts.py
"""
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

N = 96          # torus side for the test
GENS = 240      # generations each candidate must survive
MAX_FILL = 0.10 # population must stay under this fraction of the torus (no dense soup)
MIN_POP = 30    # and stay at least this large at the end
OUT = os.path.join(os.path.dirname(__file__), "..", "captures", "life_rule_starts.txt")

# Rules from life_gallery.c, as (birth_mask, survive_mask); bit n set means n neighbours.
LIFE_RULES = {
    0: (0x008, 0x00C), 1: (0x048, 0x00C), 2: (0x004, 0x000), 3: (0x1C8, 0x1D8),
    4: (0x008, 0x1FF), 5: (0x008, 0x03E), 6: (0x048, 0x026), 7: (0x0AA, 0x0AA),
    8: (0x1D0, 0x1E8), 9: (0x1E8, 0x1E0), 10: (0x038, 0x020), 11: (0x148, 0x034),
    12: (0x008, 0x1F0), 13: (0x038, 0x0F0), 14: (0x1F0, 0x03C), 15: (0x1C8, 0x1EC),
    16: (0x002, 0x002), 17: (0x0A8, 0x10C), 18: (0x018, 0x018), 19: (0x0AA, 0x155),
    27: (0x01C, 0x000), 28: (0x008, 0x01E), 29: (0x1C2, 0x035), 30: (0x0C9, 0x08C),
    31: (0x0A8, 0x12A), 32: (0x102, 0x001), 33: (0x004, 0x018), 34: (0x008, 0x00F),
    35: (0x087, 0x180), 36: (0x088, 0x10E),
}

# Shapes as (x, y) cells, y down.
SHAPES = {
    "r_pentomino": [(1, 0), (2, 0), (0, 1), (1, 1), (1, 2)],
    "acorn": [(1, 0), (3, 1), (0, 2), (1, 2), (4, 2), (5, 2), (6, 2)],
    "glider": [(1, 0), (2, 1), (0, 2), (1, 2), (2, 2)],
    "diehard": [(6, 0), (0, 1), (1, 1), (1, 2), (5, 2), (6, 2), (7, 2)],
    "blinker_pair": [(0, 0), (1, 0), (2, 0), (5, 0), (6, 0), (7, 0)],
}


def tiled(shape, copies=5, spacing=9):
    """A copies x copies lattice of one shape, so the start covers more of the screen."""
    cells = []
    for gy in range(copies):
        for gx in range(copies):
            for x, y in SHAPES[shape]:
                cells.append((x + gx * spacing, y + gy * spacing))
    return cells


def soup(seed, density, size=24):
    rng = random.Random(seed)
    return [(x, y) for y in range(size) for x in range(size) if rng.random() < density]


def candidates():
    """Yield (label, cells) in order of preference. Screen-filling starts come first;
    single small shapes come last, since they would be only a few cells across on screen."""
    for shape in SHAPES:
        yield f"{shape} (5x5 lattice)", tiled(shape)
    for density in (0.10, 0.15, 0.20):
        for seed in range(1, 7):
            yield f"soup density {density} seed {seed}", soup(seed, density)
    for shape in SHAPES:
        yield f"{shape} (single)", SHAPES[shape]


def centred(cells):
    """Move cells to the middle of the torus."""
    if not cells:
        return set()
    w = max(x for x, _ in cells) + 1
    h = max(y for _, y in cells) + 1
    ox, oy = N // 2 - w // 2, N // 2 - h // 2
    return {((x + ox) % N, (y + oy) % N) for x, y in cells}


def step(cells, birth, surv):
    counts = {}
    for x, y in cells:
        for dy in (-1, 0, 1):
            for dx in (-1, 0, 1):
                if dx or dy:
                    key = ((x + dx) % N, (y + dy) % N)
                    counts[key] = counts.get(key, 0) + 1
    out = set()
    for key, n in counts.items():
        if key in cells:
            if surv & (1 << n):
                out.add(key)
        elif birth & (1 << n):
            out.add(key)
    return out


def passes(cells, rule):
    birth, surv = rule
    pops = []
    for _ in range(GENS):
        cells = step(cells, birth, surv)
        pops.append(len(cells))
        if not cells or max(pops) > MAX_FILL * N * N:
            return False, pops
    changing = len(set(pops[-60:])) > 1
    return (pops[-1] >= MIN_POP and changing), pops


def to_rle(cells, width, height):
    """Cells in a box to standard RLE, so life_seed_rle can read it."""
    out = []
    for y in range(height):
        row, run_char, run = [], None, 0
        for x in range(width):
            ch = "o" if (x, y) in cells else "b"
            if ch == run_char:
                run += 1
            else:
                if run_char:
                    row.append((run, run_char))
                run_char, run = ch, 1
        if run_char == "o":
            row.append((run, run_char))
        text = "".join((f"{n}{c}" if n > 1 else c) for n, c in row)
        out.append(text + ("$" if y < height - 1 else "!"))
    return "".join(out)


def bounds(cells):
    xs = [x for x, _ in cells]
    ys = [y for _, y in cells]
    return min(xs), min(ys), max(xs), max(ys)


def main():
    lines = ["/* Curated starts for Life rule kinds (from dev/tools/life_rule_starts.py). */"]
    report = []
    for kind in sorted(LIFE_RULES):
        rule = LIFE_RULES[kind]
        chosen = None
        for label, cells in candidates():
            ok, pops = passes(centred(cells), rule)
            if ok:
                chosen = (label, cells, pops)
                break
        if chosen is None:
            report.append(f"kind {kind}: no candidate survived; keep random soup")
            continue
        label, cells, pops = chosen
        x0, y0, x1, y1 = bounds(cells)
        norm = {(x - x0, y - y0) for x, y in cells}
        w, h = x1 - x0 + 1, y1 - y0 + 1
        rle = to_rle(norm, w, h)
        report.append(f"kind {kind}: {label}, {w}x{h}, pop end {pops[-1]}, peak {max(pops)}")
        lines.append(f'{{{kind}, {w}, {h}, "{rle}"}},  /* {label} */')
    text = "\n".join(lines) + "\n\n" + "\n".join(report) + "\n"
    with open(OUT, "w", encoding="utf-8") as f:
        f.write(text)
    print(text)
    if "--write" in sys.argv:
        write_table(lines[1:])


SRC = os.path.join(os.path.dirname(__file__), "..", "..", "src", "life_gallery.c")


def write_table(entries):
    """Replace the table between LIFE_RULE_STARTS markers in src/life_gallery.c."""
    start, end = "/* LIFE_RULE_STARTS:START */", "/* LIFE_RULE_STARTS:END */"
    with open(SRC, encoding="utf-8") as f:
        src = f.read()
    if start not in src or end not in src:
        raise SystemExit("markers missing in src/life_gallery.c")
    body = "\n".join("    " + e for e in entries)
    head, rest = src.split(start, 1)
    _, tail = rest.split(end, 1)
    new = f"{head}{start}\nstatic const LifeStart LIFE_RULE_STARTS[] = {{\n{body}\n    {{-1, 0, 0, NULL}},\n}};\n{end}{tail}"
    with open(SRC, "w", encoding="utf-8") as f:
        f.write(new)
    print(f"wrote {len(entries)} curated starts to src/life_gallery.c")


if __name__ == "__main__":
    main()
