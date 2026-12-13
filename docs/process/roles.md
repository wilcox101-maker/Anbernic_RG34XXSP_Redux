# Roles: who works on Redux, and the rules for helpers

This file is **not** loaded every turn. `AGENTS.md` points here. **The helper rules below apply only
while a helper is listed as `active` in the roster** (the owner, 2026-11-14 20:42: "Any support rules are
ignored unless auxiliary assistant is in use"). With no active helper, the lead works alone under
`AGENTS.md` and `CLAUDE.md`.

## Roster

| Role | Who | Access | State |
|---|---|---|---|
| **Owner** | the owner | everything; merges the gated PRs (`AGENTS.md`) | — |
| **Overseer** | Claude, Claudius Maximus (the owner's general-assistant chat) | may act on behalf of any role here within AGENTS.md and CLAUDE.md; logs what it does in `ACTIVITY.md`; the owner's reserved decisions stay his | active (the owner 2026-11-18) |
| **Lead** | Claude, the chat in the Redux Project named in the newest `notes/handoff-*.md` | push, PRs, merges within its standing permission, `ACTIVITY.md`, `STATUS.md`; assigns helper roles | active |
| **Advisor: Manager** | Claude, the Redux Manager Project | read-only; files in Claude Files; relays the owner's commands as `MGR for OWNER:` (`docs/commands.md`); merges PRs the owner or its decided plan hands it | active |
| **Advisor: Read Only** | Claude, review chat | read-only; reviews as `FROM-REDUX-READONLY-*` files | on call |
| **Advisor: Kernel Research** | Claude, H700 Kernel Research Project | read-only on Redux; owns the H700 KR repo | on call |
| **Advisor: Deep Research** | Claude, research chat | read-only; research reports as files | on call |
| **Helper: Grok** | Grok (xAI), the owner's account | none (GitHub access revoked 2026-11-13) | **suspended** |
| **Helper: Qwen** | local Qwen 3 on the home PC | none; works on excerpts the owner pastes (`ASK qwen`) | on call |
| **Helper: Co-Programmer** (`coprog`) | Claude chat the owner runs for Redux | `coprog/` branches and PRs; never `main`, never merges | **active** (the owner 2026-11-18 12:32) |

Advisors never push, comment, merge (except as the Manager row says) or log; their output reaches the
lead by letter (Claudius-Maximus `letters/`, the owner 2026-12-07) or the Manager relay, never through the owner. The Overseer row is the exception (CLAUDE.md "One owner").
Any other Claude chat is advisory (`CLAUDE.md`).

## Adding a helper (`ADD <name> <role>`, the owner only)
A helper is any AI the owner brings in, or an assistant the lead decides it needs (a subagent, a second
chat for a parallel task). The lead may add a *session-only* assistant without asking (a subagent
inside its own chat); anything that gets its own chat, account or repo access needs the owner's `ADD`.
1. The owner (or the lead, for a session-only assistant) names it and its task.
2. The lead adds a roster row and a role card below: **scope** (which queue items), **access**
   (none / read-only / its own branch prefix), **branch prefix** `<name>/`, **how it reports**,
   **who reviews and merges its PRs** (the lead, unless it's on the never-merge list). If it will
   write notes, add its name to `WHO` in `tools/check_notes.py`.
3. A `decision` note records it; the roster row says `active`.
4. Its opener: *"Read docs/roles.md (your card) and AGENTS.md. Your task: <item>."*

`DROP <name>` (the owner only) sets the row back to `suspended` or removes it, with a decision note.

## Helper rules (only while a helper is active)
1. `AGENTS.md`'s hard rules win over anything here. Work only the task on your card, one checkpoint
   at a time.
2. Branch `<name>/<topic>`, one topic per PR. Never push to `main` except one `ACTIVITY.md` line,
   if your card allows it.
3. Before pushing: `python tools/precheck.py`. PR body: head commit, `git diff --stat`, check output,
   a `## Not verified on device` list.
4. **Status comments** on GitHub start with `PING:` (helpers may post from the owner's account; only
   `OWNER:` comments are the owner's words). To reach the lead, comment `PING: <one line>` on the Claude
   inbox, issue #303 (PR #41 until 2026-11-18). `notify-claude.yml` comments there when a `grok/` PR opens or its CI finishes; add
   the helper's prefix to it when a new helper with repo access starts.
5. **Reviews:** the lead reviews a helper's PR and merges it if clean (in scope, no hard-rule break,
   docs consistent, nothing unverified stated as fact); small factual fixes go in a follow-up
   `claude/` PR. Larger problems go back as a `review` note.
6. **Checks:** a helper with repo access may run a scheduled check if its card says so (Grok's was
   hourly, 08:00-22:00 ET): log only on change, one notification per item. The lead runs none.
7. Notes: `from:` is the helper's name. Never edit another agent's note, except its `status:` line
   when acknowledging or closing it.

## Role cards

### Grok (suspended 2026-11-13)
- Scope when active: the queue item the owner names. Access: `grok/` branches; GitHub access to be restored by the owner.
- Reports: `PING:` on #303, `review-request` notes. Reviewed and merged by the lead.
- Reinstating: the owner restores access, `ADD grok <task>`, pastes this file's "Helper rules" and the
  card into Grok's project instructions, and sends the opener.
- History: [suspended](../../notes/2026-11-13-owner-decision-grok-suspended.md); access revoked 2026-11-13 08:11.

### Qwen (on call)
- Scope: one function or file excerpt at a time, when Claude usage runs low. No repo access.
- `ASK qwen <task>` (alias `QWEN <task>`): the lead writes a self-contained prompt (code excerpt,
  rules: C99/SDL2, no new dependencies, no file writes outside the given function, no hardware
  claims; expected output). The owner brings the answer back; the lead reviews it and commits it on a
  `claude/` branch.

### Co-Programmer (`coprog`, active since 2026-11-18)
- Added by the owner 12:32 ("Co-Programmer works for you in this project"); access and task chosen by the owner 12:33:
  own branch + PRs, first task the OSK drawing ([decision](../../notes/2026-11-18-owner-decision-add-coprog.md)).
- **Scope now:** global OSK queue item 0, drawing only: `frontend/osk/osk_draw.{c,h}` renders the Redux OSK layout
  (`frontend/term/osk.c`, unchanged) into an ARGB8888 buffer (`uint32_t *px, w, h, stride`) with Redux's 8x16
  fonts (`frontend/src/font.c`) and the Settings > UI colours (`uistyle.c`): box, keys, highlighted key, Shift
  labels, keys hidden while RetroArch runs (`osk_key_hidden` from KR's osklib, H700 PR #63). Plus host tests in
  `frontend/tests/` (pixel checks, no SDL, no device). Plain C99, no new libraries.
- **Not in scope:** `/dev/disp`, ION, uinput, evdev, start/stop, Settings, `dmenu_ln`, anything on the device. The
  lead does those.
- **Access:** branches `coprog/<topic>`, PRs into `main`. Never pushes to `main` (no ACTIVITY lines; the lead logs).
- **Reports:** `PING: <one line>` on #303; questions as `question` notes (`from: coprog`).
- **Reviews and merges:** the lead (Claude), after CI green and self-review; nothing on the never-merge list.
- **Opener:** "Read docs/process/roles.md (your card, Co-Programmer) and AGENTS.md. Your task: the OSK drawing module
  on your card. Branch coprog/osk-draw."
