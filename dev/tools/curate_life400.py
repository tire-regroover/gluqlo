#!/usr/bin/env python3
"""Curate ~300 more Conway patterns from dev/LIFE/all.zip (kinds after lib2).

Same filters as curate_life30.py (B3/S23, bounded, alive at gen 300, no still
lifes, no duplicates of anything already embedded), plus a size spread so the
band mixes small oscillators with big hasslers. Also runs the tiled check on
each pick and records which suit tiling.

Emits: C table fragment (stdout), manifest + tiled list (stderr).
usage: python3 dev/tools/curate_life300.py > dev/build/life300_fragment.c
"""
import random
import re
import sys
import zipfile

ZIP = "dev/LIFE/all.zip"
WANT = 400
MAX_SIDE = 60
MAX_CELLS = 400
MIN_CELLS = 6
GENS = 300
TORUS = 160
GAP = 4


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


def step_torus(cells):
    counts = {}
    for (x, y) in cells:
        for dx in (-1, 0, 1):
            for dy in (-1, 0, 1):
                if dx or dy:
                    k = ((x + dx) % TORUS, (y + dy) % TORUS)
                    counts[k] = counts.get(k, 0) + 1
    return {k for k, n in counts.items() if n == 3 or (n == 2 and k in cells)}


def classify(cells):
    seen = {}
    cur = frozenset(cells)
    for g in range(GENS):
        if not cur:
            return "dead", 0
        if cur in seen:
            return "osc", g - seen[cur]
        seen[cur] = g
        cur = frozenset(step_torus(cur))
    return "active", 0


def step_plain(cells):
    counts = {}
    for (x, y) in cells:
        for dx in (-1, 0, 1):
            for dy in (-1, 0, 1):
                if dx or dy:
                    k = (x + dx, y + dy)
                    counts[k] = counts.get(k, 0) + 1
    return {k for k, n in counts.items() if n == 3 or (n == 2 and k in cells)}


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
            if bx >= w + 1 or by >= h + 1 or bx < -1 or by < -1:
                return False
    return True


def main():
    src = open("src/life_gallery.c").read()
    have = set(re.findall(r'\{"([^"]+)", \d+, \d+, 90,', src))
    have_lower = {h.lower() for h in have}

    zf = zipfile.ZipFile(ZIP)
    candidates = []
    for name in zf.namelist():
        if not name.endswith(".rle"):
            continue
        stem = name[:-4]
        if stem.lower() in have_lower:
            continue
        try:
            text = zf.read(name).decode("utf-8", "replace")
        except Exception:
            continue
        m = re.search(r"^x = (\d+), y = (\d+)(?:, rule = (\S+))?", text, re.M)
        if not m:
            continue
        w, h, rule = int(m.group(1)), int(m.group(2)), m.group(3)
        if rule and rule.lower().replace(" ", "") not in ("b3/s23", "23/3"):
            continue
        if w > MAX_SIDE or h > MAX_SIDE or w < 3 or h < 3:
            continue
        body = "".join(l.strip() for l in text.splitlines()
                       if l.strip() and not l.startswith("#") and not l.startswith("x ="))
        cells = parse_rle(body)
        if not (MIN_CELLS <= len(cells) <= MAX_CELLS):
            continue
        candidates.append((stem, w, h, body, cells))

    rng = random.Random(400)
    rng.shuffle(candidates)
    picked = []
    checked = 0
    for stem, w, h, body, cells in candidates:
        if len(picked) >= WANT:
            break
        checked += 1
        if checked > 20000:
            break
        verdict, period = classify(cells)
        if verdict == "dead" or (verdict == "osc" and period == 1):
            continue
        tile = tiled_ok(cells, w, h)
        picked.append((stem, w, h, body, len(cells), verdict, period, tile))
        if len(picked) % 50 == 0:
            print(f"// ...{len(picked)} picked ({checked} checked)", file=sys.stderr)

    print("static const LifeSeed LIFE_LIB4_SEEDS[LIFE_LIB4_SEED_KIND_COUNT] = {")
    for stem, w, h, body, n, verdict, period, tile in picked:
        label = stem.replace('"', "'")
        print(f'    {{"{label}", {w}, {h}, 90, "{body}"}},')
    print("};")
    print("static const LifeRule LIFE_LIB4_RULES[LIFE_LIB4_SEED_KIND_COUNT] = {")
    for _ in picked:
        print("    {0x008, 0x00C}, /* B3/S23 */")
    print("};")

    tiled_indices = [i for i, p in enumerate(picked) if p[7]]
    print(f"// {len(picked)} picked, {len(tiled_indices)} tile-safe", file=sys.stderr)
    for i, (stem, w, h, body, n, verdict, period, tile) in enumerate(picked):
        print(f"{i}: {stem} ({w}x{h}, {n} cells, {verdict}"
              + (f" p{period}" if verdict == "osc" else "")
              + (", TILE" if tile else "") + ")", file=sys.stderr)
    print("TILED_INDICES:" + ",".join(str(i) for i in tiled_indices), file=sys.stderr)


if __name__ == "__main__":
    main()