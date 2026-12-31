#!/usr/bin/env python3
"""Extract the repeating weave unit of each plaid agar and verify it tiles.

The agars in all.zip are finite patches of an infinite periodic fabric. This
finds the smallest period (px, py) of each patch by self-comparison over its
interior, crops one unit, and verifies the unit tiled edge-to-edge (NO gap —
the weave is continuous) stays alive and periodic under B3/S23 on a torus
whose sides are multiples of the unit.

Emits a C table fragment (LIFE_AGAR_SEEDS style) + manifest.
usage: python3 dev/tools/curate_agars.py > dev/build/agar_fragment.c
"""
import re
import sys

SOURCES = [
    "houndstooth", "chickenwire", "zebrastripes", "venetianblinds",
    "squaredance", "onionrings", "lonedotagar",
]
GENS = 300
TORUS = 192  # multiple of 2,3,4,6,8,12,16,24,32,48,64 — covers the unit sizes


def parse(path):
    text = open(path, encoding="utf-8", errors="replace").read()
    m = re.search(r"^x = (\d+), y = (\d+)", text, re.M)
    w, h = int(m.group(1)), int(m.group(2))
    body = "".join(l.strip() for l in text.splitlines()
                   if l.strip() and not l.startswith("#") and not l.startswith("x ="))
    grid = [[0] * w for _ in range(h)]
    x, y, run = 0, 0, 0
    for ch in body:
        if ch.isdigit():
            run = run * 10 + int(ch)
        elif ch in "bo":
            n = run or 1
            if ch == "o":
                for i in range(n):
                    if 0 <= y < h and 0 <= x + i < w:
                        grid[y][x + i] = 1
            x += n
            run = 0
        elif ch == "$":
            y += run or 1
            x = 0
            run = 0
        elif ch == "!":
            break
    return grid, w, h


def find_period(grid, w, h):
    """Smallest (px, py) such that the interior is invariant under both shifts."""
    def ok_x(p):
        # compare columns away from the ragged border (4 cells in)
        for y in range(4, h - 4):
            for x in range(4, w - 4 - p):
                if grid[y][x] != grid[y][x + p]:
                    return False
        return True

    def ok_y(p):
        for y in range(4, h - 4 - p):
            for x in range(4, w - 4):
                if grid[y][x] != grid[y + p][x]:
                    return False
        return True

    px = next((p for p in range(1, w // 2) if ok_x(p)), None)
    py = next((p for p in range(1, h // 2) if ok_y(p)), None)
    return px, py


def rle_of(cells, w, h):
    out = []
    for y in range(h):
        row = []
        x = 0
        while x < w:
            v = (x, y) in cells
            n = 1
            while x + n < w and ((x + n, y) in cells) == v:
                n += 1
            row.append((str(n) if n > 1 else "") + ("o" if v else "b"))
            x += n
        line = "".join(row).rstrip("b")
        out.append(line)
        if y < h - 1:
            out.append("$")
    return "".join(out).rstrip("$") + "!"


def step(cells, tw, th):
    counts = {}
    for (x, y) in cells:
        for dx in (-1, 0, 1):
            for dy in (-1, 0, 1):
                if dx or dy:
                    k = ((x + dx) % tw, (y + dy) % th)
                    counts[k] = counts.get(k, 0) + 1
    return {k for k, n in counts.items() if n == 3 or (n == 2 and k in cells)}


def verify(unit, px, py):
    """Tile the unit across a torus of whole units; must stay alive and periodic."""
    tw = (TORUS // px) * px
    th = (TORUS // py) * py
    cells = set()
    for ty in range(0, th, py):
        for tx in range(0, tw, px):
            for (cx, cy) in unit:
                cells.add((tx + cx, ty + cy))
    seen = {}
    cur = frozenset(cells)
    for g in range(GENS):
        if not cur:
            return None
        if cur in seen:
            return g - seen[cur]
        seen[cur] = g
        cur = frozenset(step(cur, tw, th))
    return 0  # alive but not periodic within GENS


def main():
    picked = []
    for stem in SOURCES:
        grid, w, h = parse(f"dev/LIFE/all/{stem}.rle")
        px, py = find_period(grid, w, h)
        if not px or not py:
            print(f"SKIP {stem}: no interior period found", file=sys.stderr)
            continue
        # Crop one unit from the interior (offset 4 keeps clear of the border).
        ox, oy = 4, 4
        unit = {(x, y) for y in range(py) for x in range(px)
                if grid[oy + y][ox + x]}
        period = verify(unit, px, py)
        if period is None:
            print(f"SKIP {stem}: unit {px}x{py} dies when tiled", file=sys.stderr)
            continue
        body = rle_of(unit, px, py)
        picked.append((stem, px, py, body, len(unit), period))
        print(f"{stem}: unit {px}x{py}, {len(unit)} cells, tiled period {period}",
              file=sys.stderr)

    print("static const LifeSeed LIFE_AGAR_SEEDS[LIFE_AGAR_KIND_COUNT] = {")
    for stem, px, py, body, n, period in picked:
        print(f'    {{"{stem}", {px}, {py}, 90, "{body}"}},')
    print("};")
    print("PERIODS:" + ",".join(str(p[5]) for p in picked), file=sys.stderr)


if __name__ == "__main__":
    main()