#!/usr/bin/env python3
"""Simulate Life RLE patterns under their own rule (from the header), not Conway's.

life_check.py only knows Conway's rules. This reads 'rule = Bx/Sy' from each file's
header and runs that rule on a torus, reporting whether the pattern dies, settles into a
period, or stays alive, and its peak population.

usage: b2s_check.py FILE.rle [...]     FILE may be any RLE with a header line
"""
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)


def parse_rle(rle):
    """Live cells of an RLE body, as (x, y) with y down. Same format as life_check.parse_rle."""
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


def header(text):
    m = re.search(r"^x = (\d+), y = (\d+), rule = (\S+)", text, re.M)
    if not m:
        raise SystemExit("no 'x = W, y = H, rule = ...' header")
    return int(m.group(1)), int(m.group(2)), m.group(3)


def body(text):
    lines = [l.strip() for l in text.splitlines()
             if l.strip() and not l.startswith("#") and not l.startswith("x =")]
    return "".join(lines)


def rule_sets(rule):
    """Birth and survival sets from a two-state rule: 'B../S..' or the older 'S../B..' form.

    Returns None for rules this checker does not model (multi-state or non-Life-like)."""
    r = rule.strip()
    if re.fullmatch(r"[Bb][0-8]+/[Ss][0-8]*", r):
        b, sv = r.split("/")
        return {int(c) for c in b[1:]}, {int(c) for c in sv[1:]}
    if re.fullmatch(r"[0-8]*/[0-8]+", r):
        sv, b = r.split("/")
        return {int(c) for c in b}, {int(c) for c in sv}
    return None


def step(cells, birth, survive, n):
    counts = {}
    for (x, y) in cells:
        for dy in (-1, 0, 1):
            for dx in (-1, 0, 1):
                if dx or dy:
                    key = ((x + dx) % n, (y + dy) % n)
                    counts[key] = counts.get(key, 0) + 1
    return {c for c, k in counts.items()
            if (c in cells and k in survive) or (c not in cells and k in birth)}


def run(text, gens=240):
    w, h, rule = header(text)
    sets = rule_sets(rule)
    if sets is None:
        return f"rule {rule} is not modelled by this checker"
    birth, survive = sets
    start = parse_rle(body(text))
    n = max(w, h) + 40
    ox, oy = (n - w) // 2, (n - h) // 2
    cells = {((x + ox) % n, (y + oy) % n) for x, y in start}
    seen, pops, peak, period = {frozenset(cells): 0}, [len(cells)], len(cells), None
    for g in range(1, gens + 1):
        cells = step(cells, birth, survive, n)
        pops.append(len(cells))
        peak = max(peak, len(cells))
        if not cells:
            return f"dies at generation {g}, peak {peak}"
        key = frozenset(cells)
        if key in seen:
            period = g - seen[key]
            break
        seen[key] = g
    status = f"period {period}" if period else f"alive after {gens} generations"
    return f"{status}, start {pops[0]}, peak {peak}, final {pops[-1]}"


if __name__ == "__main__":
    for path in sys.argv[1:]:
        with open(path, encoding="utf-8", errors="replace") as f:
            print(f"{os.path.basename(path)}: {run(f.read())}")
