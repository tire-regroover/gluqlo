### Seed patterns

Seeds are drawn at about a third of the screen height and lifted toward white; each takes its own
hue, spread by a golden-ratio step, so neighbouring kinds differ in colour. Every seed was checked
with `dev/tools/life_check.py` (torus simulation, period and population) before inclusion. Diehard,
Toad, Beacon and Glider were tried and dropped: Diehard dies after ~130 generations, the others were
too small to read on screen.