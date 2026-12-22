## 6c. Fish scenes

_Fish: 23 kinds (0–22)._

Whole-screen underwater scenes on a 300 s cycle, behind the flip cards with the date line kept —
each a little deep-sea documentary: a focal animal with real behaviour, supporting life, undulating
terrain and a looping narrative beat. Most kinds run 60 s; the two Megapina scenes run 180 s so the
whole hunt plays out (`fish_kind_duration_ms()`).

While a fish scene shows, the sky stands down: bird flocks hide, and weather, sun, stars, leaves,
petals, sky battles, rare sky events and foreground particles all dim with the scene's own fade
(`fish_event_fade()`), easing back as the water fades out.

Each scene is a pure function of (kind, phase, scale, fade, seed) in `src/fish_gallery.c`, built
from shared helpers: banded water gradient, slanted god rays, marine snow, depth fog, a wavering
surface line, undulating floors (`floor_h`/`floor_undulate`), boulders, soft light pools
(`soft_glow`), swaying kelp, and countershaded fish. Behaviour helpers: burst-and-coast swimming
(`swim_effort`/`swim_distance`/`swim_beat`), hesitant hovering (`hover_dart`), edge-on turns instead
of mirroring (`turn_face`), squid jetting (`squid_jet`). Moving animals always enter and leave off
the screen edges — nothing teleports or vanishes in view.

The water is cold and real: hunting packs, the abyssal dark, a whale fall. Kind 22 is the one
deliberate exception. Every documentary series eventually airs its comedy special.