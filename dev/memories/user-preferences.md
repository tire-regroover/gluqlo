# User preferences — portable across projects

The owner's working style, learned over many sessions. Carry this file to any
new project; it is about the person, not the codebase.

## Communication
- VISIBLE PROGRESS (rule 2026-12-21): narrate in chat before/after every work
  chunk — what you're about to do, what a subagent is doing while it runs, the
  result after. No long silent tool-call stretches. Keep the todo list current.
  The owner reads progress in the chat text, not by watching files/terminals.
- Keep chat turns SHORT (server stream-termination bugs on long turns); commit
  small verified chunks immediately so nothing is lost if a turn dies.
- "est?" = give a time-remaining estimate to finish the current task.
- For releases: act first (check existing releases/assets, reuse verified
  artifacts), minimal narration, no long research detours.

## Autonomy & tools
- ALWAYS use subagents when possible (rule 2026-12-17): batch parallel
  read-only Explore subagents for codebase research instead of many sequential
  self-reads; apply edits in the main thread.
- Verify, don't assert: build it, capture it, look at it, test it — then claim
  it works. Pixel-identity and live captures are the standard of proof here.
- The owner runs the built binary directly (Wayland desktop; xscreensaver
  hasn't caught up). Do NOT offer `sudo make install` as a follow-up.

## Release discipline (HARD RULE, 2026-12-22)
- A release request is REVOKED by "wait" and must be RE-CONFIRMED explicitly
  after any further changes. Never infer release approval from an earlier
  message. Tag/dispatch ONLY on a fresh, explicit "release it now".
- Follow the existing release layout; never change it without asking FIRST.

## Aesthetic laws (gluqlo-specific, but the pattern generalizes)
- The screensaver NEVER has audio (2026-12-22). Music is implied through
  visuals — pulse rates are tempi, scene rhythms are the score. "We've been
  good conductors."
- Cold/real ocean, "nothing disney", no cute fish — except the one deliberate
  whimsy scene (kind 22, Dave the Diver ode).
- Alerts are dead serious: no gags, no narration, no sweeping premiere beams.
- "Exactly the same" means pixel-exact, verified — not "looks close".
- Things to avoid: rocket ships, fireflies, bouncing-pixel motes, ships shaped
  like mouse pointers or bottles, ships too bright, rain that falls sideways
  or rises.

## Memory habit (rule 2026-12-28)
- The project's knowledge must live IN THE REPO (committed, portable), not
  only in an editor-local store — for easy AI perusal and work in the future,
  on future projects as well. See dev/memories/README.md for the convention.