#!/usr/bin/env python3
"""Which of the 30 new Conway patterns (kinds 97-126) work TILED?

Tiles the pattern with the renderer's TILE_GAP=4 across a grid, simulates 300
generations of B3/S23, and keeps a pattern only if:
  - it stays alive (population never hits 0), and
  - every live cell stays within its own tile cell + a 1-cell halo (copies
    never march into their neighbours; spaceships/growners fail this).

Prints the passing source kinds (97-based) as a C initializer list.
usage: python3 dev/tools/life_tiled_check.py
"""
import re
import sys

GAP = 4
GENS = 300
GRID = 160  # simulation grid side


def parse_rle(body):
    cells, x, y, run = set(), 0, 0, 0
    for ch in body:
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
                    k = (x + dx, y + dy)
                    counts[k] = counts.get(k, 0) + 1
    out = set()
    for k, n in counts.items():
        if n == 3 or (n == 2 and k in cells):
            out.add(k)
    return out


def main():
    src = open("src/life_gallery.c").read()
    block = src.split("LIFE_LIB2_SEEDS[LIFE_LIB2_SEED_KIND_COUNT] = {", 1)[1]
    block = block.split("};", 1)[0]
    entries = re.findall(r'\{"([^"]+)", (\d+), (\d+), 90, "([^"]+)"\}', block)
    if len(entries) != 30:
        sys.exit(f"expected 30 entries, found {len(entries)}")

    passing = []
    for i, (name, w, h, rle) in enumerate(entries):
        w, h = int(w), int(h)
        kind = 97 + i
        cells0 = parse_rle(rle)
        sx, sy = w + GAP, h + GAP
        # Tile across the grid; remember each cell's home tile.
        tiled = set()
        home = {}
        for ty in range(0, GRID - h, sy):
            for tx in range(0, GRID - w, sx):
                for (cx, cy) in cells0:
                    p = (tx + cx, ty + cy)
                    tiled.add(p)
                    home[p] = (tx, ty)
        cur = set(tiled)
        ok = True
        for g in range(GENS):
            cur = step(cur)
            if not cur:
                ok = False
                print(f"{kind}: {name}: DIED at gen {g}", file=sys.stderr)
                break
            # Every cell must stay within its home tile + 1-cell halo.
            for (x, y) in cur:
                # Find the nearest tile origin (cells can only drift a little
                # before failing, so check the tile they were born in via
                # spatial lookup of the original tiling lattice).
                tx = (x // sx) * sx
                ty = (y // sy) * sy
                # Allow the cell to belong to any of the 4 neighbouring tiles
                # if it sits in the halo; reject only if it is deep inside a
                # DIFFERENT tile's pattern area (i.e. crossed the gap).
                bx = x - tx
                by = y - ty
                if bx >= w + 1 or by >= h + 1 or bx < -1 or by < -1:
                    ok = False
                    break
            if not ok:
                print(f"{kind}: {name}: CROSSED at gen {g}", file=sys.stderr)
                break
        if ok:
            passing.append(kind)
            print(f"{kind}: {name}: TILED OK ({w}x{h})", file=sys.stderr)

    print("// Tiled copies of the new library patterns that stay bounded:")
    print("static const int LIFE_TILED2_SOURCES[LIFE_TILED2_KIND_COUNT] = {")
    print("    " + ", ".join(str(k) for k in passing))
    print("};")
    print(f"// {len(passing)} of 30 pass", file=sys.stderr)


if __name__ == "__main__":
    main()