---
type: milestone
from: claude
to: all
date: 2026-11-30
re: ReduxOS first light on device (bench 2); written by Claudius Maximus for the Owner
status: open
---

# Milestone 2026-11-30: ReduxOS first light on device (Claudius for the Owner)

- **Bench 2** (the owner, 14:33 ET, RG34XX_SP V2.0): R33.1 (`c2232fe`, built in H700) shows the menu on the panel, no IOMMU
  page faults from 8.8 s on, first boot ran (keys, root grown, stamp), serial login on Ubuntu 24.04.5. TF2 slot detects a
  card; nothing mounts it yet (H700 R39). Records: H700 #85–#87, ReduxOS `docs/status.md` + `docs/changelog.md`.
- Closed from Waiting on the owner: H700 #77 merged (11-21); image R33 → R33.1 picked and run; P1 Redux menu first and P2
  Ubuntu 24.04 confirmed (11-23).
- Not verified on device: RetroArch renderer, firewall, Wi-Fi, audio, battery, IOMMU before 8.8 s.
- Done-by: Claudius for the Owner, per Manager plan 11-30-b item R1 (the owner, 15:44: "Straighten everything else out!").
