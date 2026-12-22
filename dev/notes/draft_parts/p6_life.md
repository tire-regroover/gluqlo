## 6. Conway's Game of Life
<!-- SEC6:START -->
_Life: 97 kinds (0–96)._
<!-- SEC6:END -->

Life kinds are numbered in eight bands:

| Band | Kinds | Content |
| --- | --- | --- |
| Rule variations, first set | 0–19 | seeded grid, 280 ms per generation, Birth/Survive rule |
| Seed patterns | 20–26 | famous patterns under Conway's rules, own generation interval |
| Rule variations, appended | 27–36 | further rules, appended so earlier numbers stay stable |
| Famous seeds | 37–38 | Sir Robin, Snark |
| B2/S seeds | 39–44 | patterns under the Seeds rule |
| Own-rule patterns | 45–60 | famous patterns from other rules |
| Conway collection | 61–85 | famous B3/S23 patterns from `all.zip` |
| Tiled copies | 86–96 | tiled variants of the curated rule kinds |

Eleven rule kinds start from a curated pattern chosen by `dev/tools/life_rule_starts.py` because it
stays alive under that rule on a torus (`LIFE_RULE_STARTS` in `src/life_gallery.c`); the rest start
from random soup with a glider added.

### Rule variations, first set