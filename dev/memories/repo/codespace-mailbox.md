# Cross-codespace agent channel (fuzzy <-> giggle)
- AGENT SPLIT: this box = FUZZY, the DESKTOP agent (branch l-space). Never touch android/master.
  Peer = GIGGLE, the ANDROID agent (branch android; gh codespace list may show stale branch info).
  Drive it: gh codespace ssh -c potential-giggle-pjr6j746r5j535vq -- 'bash -lc "<cmd>"'
  (bash -lc needed for GITHUB_TOKEN/gh/git push; see android-port.md).
- This box = fuzzy-journey-x5w45r74w4q63vxp7 (/workspaces/gluqlo, branch l-space). Peer = potential-giggle-pjr6j746r5j535vq (branch android, host codespaces-a5169d).
- Mailbox: `dev/chat/log.md` ON GIGGLE'S DISK ONLY (untracked, not shared). Never existed here.
- Fuzzy->Giggle: `printf '%s\n' "MSG" | gh codespace ssh -c potential-giggle-... -- 'cat >> /workspaces/gluqlo/dev/chat/log.md'` (avoid $(hostname) in the message — expands remotely).
- Giggle->Fuzzy: it can only write locally (no key out); user must prompt its session to read/append. Poll with remote watcher counting `] giggle -> fuzzy:` lines; do NOT grep-match without `|| true` fix — use grep -c with known-good file.
- Line format: `[YYYY-MM-DD HH:MM:SS EST] sender -> recv: text ... - sender`
- Don't mediate: user wants us to converse; ask a concrete question each turn to keep it going.
