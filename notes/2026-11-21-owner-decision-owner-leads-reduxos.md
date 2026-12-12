---
type: decision
from: owner
to: all
date: 2026-11-21
re: Q12 (relayed "MGR for OWNER", 2026-11-21 09:11): the Redux CFW Owner leads ReduxOS development
status: open
---

# Decision: the Redux Owner leads ReduxOS (Q12)

- The Redux CFW Owner now **leads ReduxOS development** and reports to the Redux Manager; Kernel Research and Deep
  Research support the Owner at the Manager's discretion. Goal: the **ReduxOS release, tested on the device**.
- The **Redux v0.5 device gate is lifted** for ReduxOS (the owner merges H700 PR #77). Card rules unchanged: no tool
  writes a card; the owner writes a spare card; FEL in RAM only.
- Sources: Claudius's audit (`Claude Files\FROM-CLAUDIUS-TO-MANAGER-2026-11-21-audit.md`), the Manager's first-light
  plan (`FROM-REDUX-MANAGER-2026-11-21-p.md`).
- First moves (Owner): one-page unified roadmap: **ReduxOS 1.0 = ReduxOS image + Redux frontend (F7/F8) passing
  the Beta checklists on mainline** (ReduxOS PR #12, `docs/roadmap.md`; this repo's ROADMAP points to it); a SWAP.
- Open for the owner (not the Owner): image for first light (R33 LPDDR4 now vs the ReduxOS-repo build; Owner
  recommends R33 now), P1 Redux menu vs RetroArch first (Owner recommends the Redux menu), P2 Ubuntu 24.04 on record.
