# Project memory — the portable AI knowledge base

This directory is the project's persistent memory for AI coding agents. It is
committed to git, so it travels with the repo: any future session, any tool,
any machine can read it. **Start at `/AGENTS.md` in the repo root** — it points
here and states the house rules.

## Layout

    dev/memories/
      README.md            this file — the convention
      user-preferences.md  the owner's working style (portable across projects)
      repo/                topic notes: facts, gotchas, decisions, user laws
      session/             historical session state (dated, kept for reference)

## The convention (for any AI agent, any project)

1. **Read before working.** `AGENTS.md` → this README → the topic notes relevant
   to the task. The notes record things that are NOT obvious from the code:
   user decisions, failed approaches, environment gotchas, release rules.
2. **Write as you learn.** When you discover a gotcha, a user rule, or a
   verified fact that a future session would otherwise re-learn the hard way,
   add it to the matching `repo/*.md` (or create a new topic file). Keep entries
   short: dated bullets, exact names/paths/commits, no prose essays.
3. **Commit memory with the work.** Memory updates ride the same commit/push as
   the code change they describe, so the knowledge is never stranded on one
   machine. Editor-local memory stores (e.g. Copilot `/memories/repo/`) are a
   cache — this directory is the source of truth.
4. **Correct, don't accumulate.** When a note goes stale (a revert, a rename, a
   superseded decision), edit it in place. Mark settled things SETTLED with a
   date so nobody re-opens them.
5. **User laws are sacred.** Entries marked USER LAW / HARD RULE / user
   direction are explicit owner decisions. Never silently undo them; if a task
   seems to require it, ask first.

## Portability to a new project

Copy the pattern, not the content: an `AGENTS.md` at the root pointing at a
committed `memories/` (or `dev/memories/`) directory, plus
`user-preferences.md` carried over from the owner's previous project. The
topic notes themselves are project-specific and stay with their repo.