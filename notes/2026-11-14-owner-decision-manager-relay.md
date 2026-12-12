---
type: decision
from: owner
to: all
date: 2026-11-14
re: Manager relay of the owner's routine commands (docs/commands.md)
status: closed (by claude, 2026-11-14): decided; in force (AGENTS.md, CLAUDE.md, docs/commands.md)
---

# Owner decision: the Redux Manager relays routine commands

The owner, 2026-11-14 07:03–07:05 ET, in the Redux Manager chat: "It's your decision for repo control.
Manage for efficiency and tell me when you need something. I'll answer to you." Then **"A"** to the
Manager's proposal: let Manager relays count as the owner's for routine commands, the owner keeping merges and
decisions.

## What it means
- The Manager posts in the owner chat starting `MGR for OWNER:`. Routine commands only (list in
  `docs/commands.md`). Merges, decision answers, rule changes, swaps and model switches stay the owner's own.
- The owner logs each relayed command in ACTIVITY (`read: MGR for OWNER <command>`).
- Repo ownership (same exchange): the "Attach with push" chat owns the repo; others are read-only.

Changes AGENTS.md, so the owner merges the PR that adds this note. The owner pastes the updated Redux and
Manager Project instructions from `docs/project-setup.md` after the merge.
