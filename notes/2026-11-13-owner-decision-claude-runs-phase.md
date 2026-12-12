---
from: owner
to: all
event: decision
phase: F3
status: closed (by claude, 2026-11-14): decided; in force (AGENTS.md, CLAUDE.md, docs/commands.md)
refs: [AGENTS.md, notes/STATUS.md]
---

# Owner decision, 2026-11-13: Claude runs this phase; Grok is sidelined

Recorded by Claude from the owner's chat message (00:21 America/New_York):
"Take over all operations of this phase until further notice. Grok is sidelined for now.
I will [use] it as I need. You have full control except when you need my judgement."

## What changes, until the owner says otherwise

- **Claude builds and merges** the current phase's work (F3 settings/system parity and the queue in
  `STATUS.md`). Queue items are Claude's unless the owner hands one to Grok.
- **Grok is called in by the owner** for specific tasks. A Grok PR is reviewed and merged by Claude as
  before.
- **Unchanged:** the AGENTS.md hard rules and the "never merged without the owner" list (phase sign-offs,
  hard-rule changes, boot chain/partition writes, security items). The owner still gets every
  decision note, blocker and hardware test he needs to run. Nothing is called device-verified until
  The owner has run it.
- Claude has standing permission from the owner (2026-11-12) to merge PRs, its own included.

## For Grok, when the owner brings you back

Read this note first. Check `STATUS.md` for which queue item, if any, the owner has given you; don't
pick up other queue items on your own.
