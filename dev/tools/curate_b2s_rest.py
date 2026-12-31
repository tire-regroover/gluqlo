#!/usr/bin/env python3
"""Curate the remaining Seeds (B2/S) patterns from dev/LIFE/b2s.zip.

The .lif files are Life 1.05-era RLE with oo/bb spelling; transcode to modern
b/o, verify each under B2/S on a torus (alive at gen 300, not a still life),
and emit a C table fragment in LIFE_B2S_SEEDS style plus a manifest with
periods for the duration budget.

usage: python3 dev/tools/curate_b2s_rest.py > dev/build/b2s_rest_fragment.c
"""
import os
import re
import sys

SRC = "dev/LIFE/b2s"
MAX_SIDE = 120
MAX_CELLS = 900
GENS = 300
TORUS = 160
GAP = 4

# Already embedded as kinds 39-44 (checked against LIFE_B2S_SEEDS names).
HAVE = {"eaters", "osc-p006", "osc-p004", "c2p002", "c4d", "c1p001"}


def transcode(text):
    """Life 1.05 RLE (oo/bb) -> modern RLE (o/b), header kept."""
    lines = []
    for line in text.splitlines():
        s = line.strip()
        if not s or s.startswith("#"):
            continue
        lines.append(s)
    body = "".join(lines)
    m = re.search(r"x = (\d+), y = (\d+), rule = (\S+)", body)
    if not m:
        return None
    w, h, rule = int(m.group(1)), int(m.group(2)), m.group(3)
    if rule.replace(" ", "").lower() not in ("b2/s",):
        return None
    rest = body[m.end():]
    rest = rest.replace("oo", "o").replace("bb", "b")
    return w, h, rest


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


def step_b2s(cells):
    counts = {}
    for (x, y) in cells:
        for dx in (-1, 0, 1):
            for dy in (-1, 0, 1):
                if dx or dy:
                    k = ((x + dx) % TORUS, (y + dy) % TORUS)
                    counts[k] = counts.get(k, 0) + 1
    # B2/S: birth on exactly 2, nothing survives.
    return {k for k, n in counts.items() if n == 2}


def classify(cells):
    seen = {}
    cur = frozenset(cells)
    for g in range(GENS):
        if not cur:
            return "dead", 0
        if cur in seen:
            return "osc", g - seen[cur]
        seen[cur] = g
        cur = frozenset(step_b2s(cur))
    return "active", 0


def step_plain(cells):
    counts = {}
    for (x, y) in cells:
        for dx in (-1, 0, 1):
            for dy in (-1, 0, 1):
                if dx or dy:
                    k = (x + dx, y + dy)
                    counts[k] = counts.get(k, 0) + 1
    return {k for k, n in counts.items() if n == 2}


def tiled_ok(cells0, w, h):
    sx, sy = w + GAP, h + GAP
    cur = set()
    for ty in range(0, TORUS - h, sy):
        for tx in range(0, TORUS - w, sx):
            for (cx, cy) in cells0:
                cur.add((tx + cx, ty + cy))
    for g in range(GENS):
        cur = step_plain(cur)
        if not cur:
            return False
        for (x, y) in cur:
            bx = x - (x // sx) * sx
            by = y - (y // sy) * sy
            if bx >= w + 1 or by >= h + 1:
                return False
    return True


def main():
    picked = []
    for name in sorted(os.listdir(SRC)):
        if not name.endswith(".lif"):
            continue
        stem = name[:-4]
        if stem.lower() in HAVE:
            continue
        text = open(os.path.join(SRC, name), encoding="utf-8", errors="replace").read()
        parsed = transcode(text)
        if not parsed:
            print(f"SKIP {stem}: not B2/S or no header", file=sys.stderr)
            continue
        w, h, body = parsed
        cells = parse_rle(body)
        if not cells:
            print(f"SKIP {stem}: empty", file=sys.stderr)
            continue
        if w > MAX_SIDE or h > MAX_SIDE or len(cells) > MAX_CELLS:
            print(f"SKIP {stem}: too big ({w}x{h}, {len(cells)} cells)", file=sys.stderr)
            continue
        verdict, period = classify(cells)
        if verdict == "dead" or (verdict == "osc" and period == 1):
            print(f"SKIP {stem}: {verdict} p{period}", file=sys.stderr)
            continue
        tile = tiled_ok(cells, w, h)
        picked.append((stem, w, h, body, len(cells), verdict, period, tile))

    print("static const LifeSeed LIFE_B2S2_SEEDS[LIFE_B2S2_SEED_KIND_COUNT] = {")
    for stem, w, h, body, n, verdict, period, tile in picked:
        label = stem.replace('"', "'")
        print(f'    {{"{label}", {w}, {h}, 90, "{body}"}},')
    print("};")

    print(f"// {len(picked)} picked", file=sys.stderr)
    for i, (stem, w, h, body, n, verdict, period, tile) in enumerate(picked):
        print(f"{i}: {stem} ({w}x{h}, {n} cells, {verdict}"
              + (f" p{period}" if verdict == "osc" else "")
              + (", TILE" if tile else "") + ")", file=sys.stderr)
    print("TILED_INDICES:" + ",".join(str(i) for i, p in enumerate(picked) if p[7]),
          file=sys.stderr)


if __name__ == "__main__":
    main()