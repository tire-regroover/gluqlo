#!/usr/bin/env python3
"""Regenerate the generated tables in GLUQLO.md from the source.

Blocks in GLUQLO.md are rewritten between their markers (COUNTS also in README.md):
  CATALOGUE  live effect counts, from `./gluqlo -effect list`
  COUNTS     kind totals in the contents list and README.md's feature bullets (build)
  SEC5, SEC6 count lines under the demoscene and Life headings (build)
  BAND_*     kind ranges under each prose band heading (build and kind constants)
  SKY        rare-sky kinds, from sky_event_kinds[] in src/sky_events_02.c
  HILL       hill-event kinds, from hill_event_kinds[] in src/hill_events_02.c

A kind's description is the comment block directly above its function. Kinds
without one are marked. OVERRIDES covers functions whose comment is not
directly above them.

usage: gen_catalogue.py          rewrite the blocks in GLUQLO.md
       gen_catalogue.py --check  exit 1 if GLUQLO.md is out of date
"""
import glob
import os
import re
import subprocess
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
SRC = os.path.join(ROOT, "src")
DOC = os.path.join(ROOT, "GLUQLO.md")

# Descriptions for kinds whose function comment is not directly above the function.
OVERRIDES = {
    "sky_event_23": ("Ground glow", "A pulsing light rises from a ridge, with a soft glow over the horizon."),
    "sky_event_24": ("Folding shape", "A shape unfolds and folds along its creases, drawn as filled triangles and lines."),
    "sky_event_25": ("Bicycle", "A bicycle with spinning wheels rides along the ridge, crank and seat in place."),
    "sky_event_26": ("Creature school", "A group of five creatures swims in a wave pattern above a fish band."),
    "sky_event_27": ("Rotating cubes", "Four rotating wireframe cubes drift across the sky."),
    "sky_event_28": ("Falling cards", "Three cards tilt and flip while a coin turns above them."),
    "sky_event_29": ("Lightning bolt", "A dark red wash fills the sky while a jagged lightning bolt forks down to the ridge."),
    "sky_event_30": ("Steaming cups", "Three cups with steam rising from them sit in a row."),
    "sky_event_31": ("Sprigs", "Five sprigs of leaves sway in the wind, each with its own stem and leaves."),
    "sky_event_32": ("Lights", "Eighteen lights glow in a row, each pulsing softly in its own colour."),
    "sky_event_33": ("Burner smoke", "A burner at the base throws up curling smoke columns."),
    "sky_event_34": ("Smoke wisps", "Seven wisps of smoke rise and drift sideways."),
    "sky_event_35": ("Temple rays", "A stepped temple stands on the horizon, with light rays fanning out from above it."),
    "sky_event_36": ("Eye and tendrils", "A large eye with tendrils reaching out from it, over a dim violet wash."),
    "sky_event_37": ("Mirror", "A mirror stands in the landscape, with a rippling reflection below it."),
    "sky_event_38": ("Water glints", "A wavy water line crosses the sky, with glints moving across the surface."),
    "sky_event_39": ("Orbiting satellite", "A satellite circles a centre on an elliptical orbit."),
    "sky_event_40": ("Plane", "A small plane with a nose and tail flies across, bobbing gently."),
    "sky_event_41": ("Planet with panels", "A planet with a satellite and solar panels, orbiting in place."),
    "sky_event_42": ("Blimp", "A segmented blimp drifts across the sky, bobbing as it goes."),
    "hill_bass_session": (
        "Stair walker",
        "A charcoal figure in one of 20 hats walks down a stairway; see [section 7](#7-hill-events-and-the-stair-walker).",
    ),
}
NO_DESCRIPTION = "_No description in the source yet._"


def read_sources():
    texts = {}
    for path in glob.glob(os.path.join(SRC, "*.c")):
        with open(path, encoding="utf-8") as f:
            texts[path] = f.read()
    return texts


def table_body(text, header_regex):
    m = re.search(header_regex, text)
    if not m:
        raise SystemExit(f"kind table not found: {header_regex}")
    start = text.index("{", m.end() - 1)
    depth, i = 0, start
    while True:
        ch = text[i]
        if ch == "{":
            depth += 1
        elif ch == "}":
            depth -= 1
            if depth == 0:
                break
        i += 1
    return re.sub(r"//[^\n]*", "", text[start + 1 : i])


def identifiers(body):
    return re.findall(r"[A-Za-z_]\w*", body)


def find_definition(texts, name):
    """(comment, found): the comment lines directly above the function's definition."""
    pattern = re.compile(rf"^(?:static\s+)?void\s+{re.escape(name)}\s*\(", re.M)
    for text in texts.values():
        m = pattern.search(text)
        if not m:
            continue
        before = text[: m.start()].split("\n")
        lines = []
        for line in reversed(before[:-1]):
            s = line.strip()
            if not s.startswith("//"):
                break
            lines.append(s[2:].strip())
        lines.reverse()
        return " ".join(l for l in lines if l), True
    return "", False


def humanize(name):
    s = re.sub(r"^(hill_|sky_)", "", name).replace("_", " ").strip()
    return s[:1].upper() + s[1:] if s else name


def clean(cell):
    return cell.replace("|", "/").strip()


def kind_rows(texts, names, first_kind):
    rows = []
    for i, name in enumerate(names):
        kind = first_kind + i
        if name in OVERRIDES:
            title, desc = OVERRIDES[name]
        else:
            title = humanize(name)
            comment, found = find_definition(texts, name)
            desc = clean(comment) if comment else NO_DESCRIPTION
            if not found:
                desc = "_Function not found._"
        rows.append(f"| {kind} | {title} | {desc} |")
    return rows


def sky_block(texts):
    body = table_body(
        texts[os.path.join(SRC, "sky_events_02.c")],
        r"void \(\*const sky_event_kinds\[\]\)\(const SkyEvent \*\) = \{",
    )
    names = identifiers(body)
    rows = kind_rows(texts, names, 23)
    head = [
        f"Kinds 0-22: three classic rare-sky visuals, shared by 23 kinds. Kinds 23-{22 + len(names)}: "
        f"the {len(names)} events in `sky_event_kinds[]` (`src/sky_events_02.c`). "
        f"Total: {23 + len(names)} kinds.",
        "",
        "| Kind | Name | What it shows |",
        "| ---: | --- | --- |",
        "| 0-22 | Classic | Three classic visuals, shared between the kinds |",
    ]
    return "\n".join(head + rows), len(names)


def hill_block(texts):
    body = table_body(
        texts[os.path.join(SRC, "hill_events_02.c")],
        r"void \(\*const hill_event_kinds\[\]\)\(const HillEvent \*\) = \{",
    )
    names = identifiers(body)
    rows = kind_rows(texts, names, 0)
    head = [
        f"Kinds 0-{len(names) - 1}, in the order of `hill_event_kinds[]` (`src/hill_events_02.c`). "
        f"Kind 300 is the stair walker. Total: {len(names)} kinds.",
        "",
        "| Kind | Name | What it shows |",
        "| ---: | --- | --- |",
    ]
    return "\n".join(head + rows), len(names)


def effect_counts():
    exe = os.path.join(ROOT, "gluqlo")
    try:
        out = subprocess.run([exe, "-effect", "list"], capture_output=True, text=True, timeout=10).stdout
    except (OSError, subprocess.SubprocessError):
        return "_Build `gluqlo` first; the counts come from its `-effect list` output._"
    rows = ["| Effect | Kinds |", "| --- | ---: |"]
    for line in out.strip().split("\n"):
        m = re.match(r"(\S+)(?: \(kinds 0-(\d+)\))?$", line.strip())
        if not m:
            continue
        last = m.group(2)
        count = "1" if last is None else str(int(last) + 1)
        rows.append(f"| `{m.group(1)}` | {count} |")
    return "\n".join(rows)


def live_totals():
    """Total kinds per effect, as the build reports them: {name: count}."""
    exe = os.path.join(ROOT, "gluqlo")
    try:
        out = subprocess.run([exe, "-effect", "list"], capture_output=True, text=True,
                             timeout=10).stdout
    except (OSError, subprocess.SubprocessError):
        return None
    totals = {}
    for line in out.strip().split("\n"):
        m = re.match(r"(\S+)(?: \(kinds 0-(\d+)\))?$", line.strip())
        if m:
            totals[m.group(1)] = 1 if m.group(2) is None else int(m.group(2)) + 1
    return totals


def counts_block():
    """Overview-list counts, written from the build so they cannot drift."""
    totals = live_totals()
    if totals is None:
        return "_Build `gluqlo` first; these counts come from its `-effect list` output._"
    lines = [
        f"5. [Demoscene ({totals['demoscene']} kinds) and fractals ({totals['fractal']} kinds)](#5-demoscene)",
        f"6. [Conway's Game of Life ({totals['life']} kinds)](#6-conways-game-of-life)",
    ]
    return "\n".join(lines)


def section_block(key):
    """The count line under a section heading, from the build's live totals."""
    totals = live_totals()
    if totals is None:
        return "_Build `gluqlo` first; these counts come from its `-effect list` output._"
    if key == "SEC5":
        d, f = totals["demoscene"], totals["fractal"]
        return (f"_Demoscene: {d} kinds (0–{d - 1}). Fractal effect: {f} kinds "
                f"(0–{f - 1}).")
    d = totals["life"]
    return f"_Life: {d} kinds (0–{d - 1})._"


BAND_KEYS = ["BAND_CLASSIC", "BAND_LINEART", "BAND_FRACTAL", "BAND_RULE1",
             "BAND_SEED", "BAND_RULE2", "BAND_FAMOUS", "BAND_B2S", "BAND_MIRROR", "BAND_LIB"]


KIND_CONSTANTS = ["LIFE_RULE_KIND_COUNT", "LIFE_SEED_KIND_COUNT", "LIFE_EXTRA_RULE_KIND_COUNT",
                  "LIFE_LATE_SEED_KIND_COUNT", "LIFE_B2S_SEED_KIND_COUNT", "LIFE_MIRROR_SEED_KIND_COUNT", "LIFE_LIB_SEED_KIND_COUNT",
                  "CLASSIC_DEMOSCENE_KINDS"]


def constants():
    """The kind-count constants, each defined exactly once as `NAME = <integer>,` in src/."""
    found = {name: [] for name in KIND_CONSTANTS}
    for path in glob.glob(os.path.join(SRC, "*.[ch]")):
        with open(path, encoding="utf-8") as f:
            text = f.read()
        for name in KIND_CONSTANTS:
            for m in re.finditer(r"\b%s\s*=\s*(\d+)\s*," % name, text):
                found[name].append((int(m.group(1)), os.path.basename(path)))
    values = {}
    for name, defs in found.items():
        if len(defs) != 1:
            raise SystemExit(f"{name} must be defined exactly once in src/, found {len(defs)}: {defs}")
        values[name] = defs[0][0]
    return values


def band_ranges(totals):
    """Kind ranges for each prose band, computed from the constants and the build's totals."""
    c = constants()
    rule, seed = c["LIFE_RULE_KIND_COUNT"], c["LIFE_SEED_KIND_COUNT"]
    extra, late = c["LIFE_EXTRA_RULE_KIND_COUNT"], c["LIFE_LATE_SEED_KIND_COUNT"]
    b2s = c["LIFE_B2S_SEED_KIND_COUNT"]
    mirror = c["LIFE_MIRROR_SEED_KIND_COUNT"]
    lib = c["LIFE_LIB_SEED_KIND_COUNT"]
    classic = c["CLASSIC_DEMOSCENE_KINDS"]
    demo, fractal, life = totals["demoscene"], totals["fractal"], totals["life"]
    if life != rule + seed + extra + late + b2s + mirror + lib:
        raise SystemExit("Life bands do not add up to the build's Life total; check the kind constants")
    return {
        "BAND_CLASSIC": (0, classic - 1),
        "BAND_LINEART": (classic, demo - 1),
        "BAND_FRACTAL": (0, fractal - 1),
        "BAND_RULE1": (0, rule - 1),
        "BAND_SEED": (rule, rule + seed - 1),
        "BAND_RULE2": (rule + seed, rule + seed + extra - 1),
        "BAND_FAMOUS": (rule + seed + extra, rule + seed + extra + late - 1),
        "BAND_B2S": (rule + seed + extra + late, rule + seed + extra + late + b2s - 1),
        "BAND_MIRROR": (rule + seed + extra + late + b2s, rule + seed + extra + late + b2s + mirror - 1),
        "BAND_LIB": (rule + seed + extra + late + b2s + mirror, life - 1),
    }


def band_block(key, totals):
    lo, hi = band_ranges(totals)[key]
    return f"_Kinds {lo}\u2013{hi}._"


def blocks():
    """Every generated body. Build-dependent blocks are included only when the build exists."""
    texts = read_sources()
    sky, n_sky = sky_block(texts)
    hill, n_hill = hill_block(texts)
    out = {"SKY": sky, "HILL": hill}
    totals = live_totals()
    if totals is not None:
        out["CATALOGUE"] = effect_counts()
        out["COUNTS"] = counts_block()
        out["SEC5"] = section_block("SEC5")
        out["SEC6"] = section_block("SEC6")
        for key in BAND_KEYS:
            out[key] = band_block(key, totals)
    return out, n_sky, n_hill

def splice(doc, name, body):
    start, end = f"<!-- {name}:START -->", f"<!-- {name}:END -->"
    if start not in doc or end not in doc:
        raise SystemExit(f"marker pair missing in GLUQLO.md: {name}")
    s = doc.index(start) + len(start)
    e = doc.index(end)
    return doc[:s] + "\n" + body + "\n" + doc[e:]


def readme_counts_block():
    totals = live_totals()
    if totals is None:
        return None
    return "\n".join([
        f"- Demoscene effects: {totals['demoscene']} kinds, including classic effects and a line-art gallery.",
        f"- Fractals: {totals['fractal']} kinds (Julia sets, Mandelbrot variants, Newton basins), scheduled as their own effect.",
        f"- Conway's Game of Life: {totals['life']} kinds, including the Gosper guns, the famous Sir Robin knightship and Snark reflector, and seeds such as Pentadecathlon, a spaceship, Acorn and Pulsar.",
    ])


def main():
    build = live_totals() is not None
    bodies, n_sky, n_hill = blocks()
    with open(DOC, encoding="utf-8") as f:
        doc = f.read()
    new = doc
    for name, body in bodies.items():
        new = splice(new, name, body)
    readme = os.path.join(ROOT, "README.md")
    with open(readme, encoding="utf-8") as f:
        readme_text = f.read()
    new_readme = readme_text
    if build:
        new_readme = splice(readme_text, "COUNTS", readme_counts_block())
    if "--check" in sys.argv:
        if not build:
            print("cannot check: build gluqlo first (the build-dependent blocks need its -effect list)")
            sys.exit(2)
        ok = new == doc and new_readme == readme_text
        print("up to date" if ok else "OUT OF DATE")
        sys.exit(0 if ok else 1)
    if not build:
        print("gluqlo not built: rewrote only the source-derived SKY and HILL blocks; build to update the rest")
    with open(DOC, "w", encoding="utf-8") as f:
        f.write(new)
    with open(readme, "w", encoding="utf-8") as f:
        f.write(new_readme)
    print(f"rare sky: {n_sky} entries (+23 classic); hill: {n_hill} kinds; GLUQLO.md and README.md updated")

if __name__ == "__main__":
    main()
