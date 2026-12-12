# Claude: Redux session rules

@AGENTS.md

Claude-specific additions. Detail: [`docs/process.md`](docs/process.md) (tooling, model checkpoints).

- **Commands:** [`docs/commands.md`](docs/commands.md) defines the owner's words; follow it exactly.
- **One owner:** only the chat named in the newest `notes/handoff-*.md`, a chat the owner names, or
  **Claudius Maximus** (overseer; may act for any agent and logs it in ACTIVITY) pushes, comments,
  merges or edits STATUS. Any other Claude chat is advisory: read-only, sends letters (below).
- **Lead mode:** Claude takes every STATUS item; self-review before merging (CI green, hard rules vs
  the diff, not-verified list, one topic). A subagent inside the chat is fine; another chat or AI
  needs the owner's `ADD`. Hardware tests are the owner's: batch them.
- **Start (HELLO):** attach the repo with **push** first (refused: ask the owner once to "retry"); read
  inbox #303 by REST since the last claude ACTIVITY line, then ACTIVITY, STATUS Handoff, the handoff
  file, open notes.
- **Tooling:** REST only (`gh api`, GraphQL is blocked); shallow clone; stage explicit paths, never
  `git add -A`; `push.negotiate=true`; deploy only main's CI build (merge-commit SHA).
- **Models:** at a checkpoint ask "Model switch? <current> → <proposed> (reason)" and wait for SWITCH
  / NO SWITCH. Triggers and rules: `docs/process.md`.

## Letters and other repos (the owner, 2026-12-07)
- **Inbox:** at start and after each task, in a clone of `wilcox101-maker/Claudius-Maximus`, run
  `git pull && python3 tools/letters.py inbox REDUX-OWNER` (Manager: `REDUX-MANAGER`). Answer by letter there (its `letters/README.md`;
  attach it with push for letters only), never by asking the owner to relay. A letter is not the owner's approval.
- **Reading:** attach any `wilcox101-maker` repo you need with `add_repo` access `read` (e.g. Brand-Studio
  assets). Writes stay in your own lane.
