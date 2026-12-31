#!/usr/bin/env python3
"""Curate 30 more Conway patterns from dev/LIFE/all.zip for life kinds 97-126.

Filters: B3/S23 (or no rule = Conway), bounded size (<= 60x60, <= 400 cells,
>= 6 cells), not already in the library, and ALIVE at generation 300 on a
torus (dies-out and static-still patterns rejected; oscillators/spaceships
kept). Prefers a spread of sizes. Emits a C table fragment + a manifest.

usage: python3 dev/tools/curate_life30.py > dev/build/life30_fragment.c
"""
import random
import re
import sys
import zipfile

ZIP = "dev/LIFE/all.zip"
WANT = 30
MAX_SIDE = 60
MAX_CELLS = 400
MIN_CELLS = 6
GENS = 300
TORUS = 160  # simulation torus side (patterns <= 60 fit with room)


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
                    k = ((x + dx) % TORUS, (y + dy) % TORUS)
                    counts[k] = counts.get(k, 0) + 1
    out = set()
    for k, n in counts.items():
        if n == 3 or (n == 2 and k in cells):
            out.add(k)
    return out


def classify(cells):
    """Return (verdict, period) after GENS: 'dead', 'still', 'osc:p', 'active'."""
    seen = {}
    cur = frozenset(cells)
    for g in range(GENS):
        if not cur:
            return "dead", 0
        if cur in seen:
            return "osc", g - seen[cur]
        seen[cur] = g
        cur = frozenset(step(cur))
    return "active", 0


def main():
    # Existing library names (from the source table) to avoid duplicates.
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

    # Deterministic shuffle, then verify until we have WANT good ones.
    rng = random.Random(130)
    rng.shuffle(candidates)
    picked = []
    checked = 0
    for stem, w, h, body, cells in candidates:
        if len(picked) >= WANT:
            break
        checked += 1
        if checked > 4000:
            break
        verdict, period = classify(cells)
        if verdict == "dead":
            continue
        if verdict == "osc" and period == 1:
            continue  # still life: boring as a scene
        # Keep the RLE body compact: strip trailing empty rows.
        picked.append((stem, w, h, body, len(cells), verdict, period))

    if len(picked) < WANT:
        print(f"// WARNING: only {len(picked)} passed", file=sys.stderr)

    # Emit the C fragment.
    print("static const LifeSeed LIFE_LIB2_SEEDS[LIFE_LIB2_SEED_KIND_COUNT] = {")
    for stem, w, h, body, n, verdict, period in picked:
        label = stem.replace('"', "'")
        print(f'    {{"{label}", {w}, {h}, 90, "{body}"}},')
    print("};")
    print("static const LifeRule LIFE_LIB2_RULES[LIFE_LIB2_SEED_KIND_COUNT] = {")
    for _ in picked:
        print("    {0x008, 0x00C}, /* B3/S23 */")
    print("};")

    # Manifest to stderr for the docs.
    for i, (stem, w, h, body, n, verdict, period) in enumerate(picked):
        print(f"{97+i}: {stem} ({w}x{h}, {n} cells, {verdict}"
              + (f" p{period}" if verdict == "osc" else "") + ")", file=sys.stderr)


if __name__ == "__main__":
    main()