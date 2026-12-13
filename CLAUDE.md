# Claude: Redux session rules

@AGENTS.md

Claude-specific additions. Detail: [`docs/process/process.md`](docs/process/process.md) (tooling, model checkpoints).

- **Commands:** [`docs/process/commands.md`](docs/process/commands.md) defines the owner's words; follow it exactly.
- **One owner:** only the chat named in the newest `notes/handoff-*.md`, a chat the owner names, or Claudius
  (logs it in ACTIVITY) pushes, comments, merges or edits STATUS. Any other Claude chat is advisory: read-only,
  sends letters.
- **Lead mode:** Claude takes every STATUS item; self-review before merging (CI green, hard rules vs
  the diff, not-verified list, one topic). A subagent inside the chat is fine; another chat or AI
  needs the owner's `ADD`. Hardware tests are the owner's: batch them.
- **Start (HELLO):** attach the repo with **push** first (refused: ask the owner once to "retry"); read
  inbox #303 by REST since the last claude ACTIVITY line, then ACTIVITY, STATUS Handoff, the handoff
  file, open notes.
- **Tooling:** shared git rules (agent-rules §6); deploy only main's CI build (merge-commit SHA).
- **Models:** at a checkpoint ask "Model switch? <current> → <proposed> (reason)" and wait for SWITCH
  / NO SWITCH. Triggers and rules: `docs/process/process.md`.

- **Letters** (the owner, 2026-12-07): at start and after each task, `python3 tools/letters.py inbox REDUX-OWNER`
  (Manager: `REDUX-MANAGER`) in a Claudius-Maximus clone; procedure in agent-rules §5.
