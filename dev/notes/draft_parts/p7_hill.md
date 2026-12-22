## 7. Hill events and the stair walker

`hill_event` has 321 kinds (§7a). Kind 300 is the stair walker; when a hill event is picked, kind
300 is nine times as likely as each other kind.

**The walker.** A charcoal figure in one of 20 hat designs, chosen once per occurrence: all black,
no band, tilted 14 degrees. About one figure in five carries a brown walking cane. The feet
alternate, each planted on alternate treads and hovering above them — the walk never touches the
stairs. The walker starts standing on the top step, holds through the 4 s fade-in plus about a
second, then walks down.

**The stairs** are orange (most often), mustard, blue or green, chosen per occurrence, darkening as
the sun sets. Pink is not used. This is a design decision, not an oversight.

**The sun** crosses the sky slowly with a steady halo: six discs, 32 spikes, 16 rays, expanding
rings, a ring of 24 dots and a shaded disc. Nothing pulses or flickers.

**`stair_walk`** is a separate timed effect: one run per 27.5-minute slot, starting at a random
point in the slot, lasting 50 s, at top priority so nothing blocks it. Its overall rate, including
random hill-event runs, is unmeasured (§16).

### 7a. Hill event kinds (generated)