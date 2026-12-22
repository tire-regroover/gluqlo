#!/usr/bin/env python3
"""Assemble the GLUQLO.md manual-style draft from hand-written prose parts
plus the generated tables copied verbatim from the current document."""
import re
from pathlib import Path

root = Path(__file__).resolve().parents[2]
src = (root / "GLUQLO.md").read_text(encoding="utf-8")
out = []

def part(name):
    out.append((root / "dev/notes/draft_parts" / name).read_text(encoding="utf-8").rstrip() + "\n")

def block(start, end):
    """Copy a generated block, markers included, verbatim."""
    i = src.index(start)
    j = src.index(end, i) + len(end)
    out.append(src[i:j] + "\n")

def table(after, before):
    """Copy the first markdown table between two anchors, verbatim."""
    seg = src.split(after, 1)[1].split(before, 1)[0]
    lines = seg.splitlines()
    rows, started = [], False
    for ln in lines:
        if ln.startswith("|"):
            started = True
            rows.append(ln)
        elif started:
            break
    assert rows, f"no table between {after!r} and {before!r}"
    out.append("\n".join(rows) + "\n")

part("p1_front.md")
part("p2_run.md")
part("p3_arch.md")
part("p4_sched.md")
table("### Schedule of every effect", "### Effect counts")
part("p4b_counts.md")
block("<!-- CATALOGUE:START -->", "<!-- CATALOGUE:END -->")
part("p5_demo.md")
block("<!-- BAND_CLASSIC:START -->", "<!-- BAND_CLASSIC:END -->")
table("<!-- BAND_CLASSIC:END -->", "### Line-art gallery")
part("p5b_lineart.md")
block("<!-- BAND_LINEART:START -->", "<!-- BAND_LINEART:END -->")
table("<!-- BAND_LINEART:END -->", "### Fractal gallery")
part("p5c_fractal.md")
block("<!-- BAND_FRACTAL:START -->", "<!-- BAND_FRACTAL:END -->")
table("<!-- BAND_FRACTAL:END -->", "## 6. Conway")
part("p6_life.md")
block("<!-- BAND_RULE1:START -->", "<!-- BAND_RULE1:END -->")
table("<!-- BAND_RULE1:END -->", "### Rule variations, appended")
part("p6b_rule2.md")
block("<!-- BAND_RULE2:START -->", "<!-- BAND_RULE2:END -->")
table("<!-- BAND_RULE2:END -->", "### Seed patterns")
part("p6c_seed.md")
block("<!-- BAND_SEED:START -->", "<!-- BAND_SEED:END -->")
table("<!-- BAND_SEED:END -->", "### Famous seeds")
part("p6d_famous.md")
block("<!-- BAND_FAMOUS:START -->", "<!-- BAND_FAMOUS:END -->")
table("<!-- BAND_FAMOUS:END -->", "### Seeds of the B2/S rule")
part("p6e_b2s.md")
block("<!-- BAND_B2S:START -->", "<!-- BAND_B2S:END -->")
table("<!-- BAND_B2S:END -->", "### Famous patterns under their own rules")
part("p6f_mirror.md")
block("<!-- BAND_MIRROR:START -->", "<!-- BAND_MIRROR:END -->")
table("<!-- BAND_MIRROR:END -->", "### Famous Conway-rule patterns")
part("p6g_lib.md")
block("<!-- BAND_LIB:START -->", "<!-- BAND_LIB:END -->")
table("<!-- BAND_LIB:END -->", "### Tiled copies")
part("p6h_tiled.md")
table("### Tiled copies", "## 6b. Tree scenes")
part("p6b_trees.md")
table("## 6b. Tree scenes", "## 6c. Fish scenes")
part("p6c_fish.md")
table("## 6c. Fish scenes", "## 6a. Retro game scenes")
part("p6a_retro.md")
table("## 6a. Retro game scenes", "## 7. Hill events")
part("p7_hill.md")
block("<!-- HILL:START -->", "<!-- HILL:END -->")
part("p8_sky.md")
block("<!-- SKY:START -->", "<!-- SKY:END -->")
part("p9_battles.md")
table("### Battle flyby", "### Dogfight")
part("p9b_dogfight.md")
table("### Dogfight", "### Background battle")
part("p9c_bg.md")
table("### Background battle", "### Fleet battle")
part("p9d_fleet.md")
table("### Fleet battle", "## 10. Atmosphere")
part("p10_misc.md")
table("### Atmosphere", "### Foreground")
part("p10b_fg.md")
table("### Foreground", "### Long scene")
part("p10c_long.md")
table("### Long scene", "### World jump")
part("p10d_jump.md")
table("### World jump", "### Alien weather")
part("p10e_alien.md")
table("### Alien weather", "### Screen fade")
part("p10f_fade.md")
part("p11_weather.md")
part("p12_typo.md")
part("p13_dev.md")
part("p14_release.md")
part("p15_history.md")
part("p16_issues.md")

draft = "\n---\n\n".join(out)
# The COUNTS markers wrap the two generated TOC lines; keep them intact.
(root / "dev/notes/GLUQLO-draft.md").write_text(draft, encoding="utf-8")
print("wrote dev/notes/GLUQLO-draft.md:", len(draft.splitlines()), "lines")