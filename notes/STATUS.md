# Status board

Current state only, kept under about 5 KB. Finished items move to [status-archive.md](status-archive.md);
who did what and when is in [ACTIVITY.md](ACTIVITY.md).

| Track | Phase | State |
|---|---|---|
| Kernel | 0 dissect stock · 1 stock-kernel tweaks | done · boots on device |
| ReduxOS | mainline image + Redux frontend (1.0) | Owner leads (Q12); **first light on device 2026-11-30** (R33.1, bench 2; [event](2026-11-30-claude-milestone-reduxos-first-light.md)); next: TF2 mount (H700 R39), bench 3 |
| Frontend | F0, F1, F2 | signed off (F2: 2026-11-12) |
| Frontend | F3 settings parity | signed off 2026-11-16 ([note](2026-11-16-dale-phase-gate-f3-signed-off.md)) |
| Frontend | F4 power and lid | signed off 2026-11-16 ([note](2026-11-16-dale-phase-gate-f4-signed-off.md)) |
| Frontend | F5 Engineering Mode | signed off 2026-11-17 ([note](2026-11-17-dale-phase-gate-f5-signed-off.md)); heat-guard cap and 30 min run in the Beta exit test |

## Handoff (updated 2026-12-01, Owner): start here in a new chat
- Newest handoff is [handoff-2026-11-21.md](handoff-2026-11-21.md) (stale for ReduxOS; a new one at the next SWAP). Since then: ACTIVITY from 2026-11-30 and the Manager letters in Claudius-Maximus `letters/` (12-01-a/-b). The Owner works under the Redux Manager; any new task comes as a Manager letter; name the board id in every branch, PR and commit.
- New chats: `HELLO` in the Redux Project, from the desktop app on DLN-DALEW2; attach ReduxOS-Allwinner-H700 with push too ([Q12](2026-11-21-dale-decision-owner-leads-reduxos.md)). Lessons: [handoff-2026-11-13.md](handoff-2026-11-13.md).
- Inbox: issue #303. Deploy only main's CI build (Releases → dev; title bar `v0.1-dev - <merge sha>`). Device: home ~192.168.1.13, work 172.16.3.178.

## Waiting on Dale
- **Bench 3 on the H700 R33.2 card** (R33.1 + R39/R40/R41/R34, panel patch regenerated locally), with the Manager's run sheet: full-boot IOMMU, renderer, firewall, TF2 mount (R39), clock floor (R41). Needs DR's sha256 and the Owner's card approval first; Dale picks the time (~45 min).
- **ReduxOS's own card** stays dark until Dale's **PANEL-A** call (DR's PANEL-PATH options note).
- **Stock-kernel line:** OSK probe K24-K28 (kit in Claude Files), then Keyboard On; device checks #259, #283/#284, Bluetooth, #149, Favorites (#313).
- Save the `redux-session` skill proposal (inbox #303). AGENTS.md + CLAUDE.md trim (6.3 KB vs ~6 KB; rule files).

## Queue (in order; all Claude unless marked)
0. **ReduxOS 1.0 (top, Q12):** [roadmap](https://github.com/wilcox101-maker/ReduxOS-Allwinner-H700/blob/main/docs/roadmap.md). S1 image in the ReduxOS repo (DR), S2 first light done (bench 2), S3 bring-up, **S4 frontend port**: `platform_mainline.c` + mainline input map started (#315, desk; next: input reader by name, backlight, audio), S5 release candidate.
1. **Global on-screen keyboard (stock line):** on main (Settings > Keyboard, default Off); next K24-K28 probe, then Keyboard On. Decisions: [UI A](2026-11-18-dale-decision-osk-ui.md), [chord/RetroArch](2026-11-18-dale-decision-global-osk-2.md).
2. **#185 re-check** ([hw-result](2026-11-16-dale-hw-result-185.md)): #202, #203, Favorites (#313) built; short device re-check.
3. **Built, not yet on device:** UI font/colour settings (#259), Bluetooth at start (#286), Redux Terminal CJK (#283/#284).
4. **F6:** Wi-Fi off unless needed; Power & Lid page; BIOS/DOS front-ends for the stock apps (Video first); a Redux network page for nmtui. Needs FFplay.sh from the device.
5. **Redux Terminal follow-ups** ([plan](2026-11-17-claude-question-terminal-apps.md)): picker in Terminal/htop (#285 log); then Music, Video, Bluetooth, Documents; drop the vsync helper once device-checked.
6. **Installer B** (TF2 package, hold-A) after A is device-checked; tagged Beta releases (`v0.5-beta.N`) near Beta. Extras installer (#149) REFUSED path + fresh install on device.
- Backlog: System Update (release builds), DOS layout/Mode ([inspiration](2026-11-17-dale-message-dos-gui-inspiration.md)), boot image picker, ASCII art maker, PC link (Dale-gated), Expert Mode, chiptune composer (after 1.0), Wi-Fi idle scanning, features.ini, ZRAM (1.x).

## Improvement ideas (Dale's `IMPROVE` lists them)
- Audit stock boot jobs and menu actions Redux dropped ([message](2026-11-17-dale-message-stock-scripts-audit.md)): SD hot-plug (`mmc_new.sh add`), `setNDS.sh run`, Saturn BIOS/Flycast setup; a `ps` diff stock vs Redux would settle it.
- StockOS MOD v4.1.0 device half (BT headset + reconnect, boot time) once Dale's card is up; desk half: nothing to reuse ([ReduxOS #21](https://github.com/wilcox101-maker/ReduxOS-Allwinner-H700/pull/21)).

## Open notes
- 2026-11-21-dale-decision-owner-leads-reduxos.md: Q12, Owner leads ReduxOS
- 2026-11-18-dale-decision-osk-ui.md, 2026-11-18-dale-decision-global-osk-2.md, 2026-11-18-dale-decision-add-coprog.md: keyboard UI A, chord, Co-Programmer
- 2026-11-16-dale-hw-result-f4.md, 2026-11-16-dale-hw-result-reads-f4.md, 2026-11-16-dale-hw-result-reads-f4-2.md, 2026-11-16-dale-hw-result-185.md: device results still feeding the queue
- 2026-11-16-dale-decision-app-screens-card-picker.md: card picker; BIOS/DOS app screens
- 2026-11-14-dale-decision-mainline-cpu-table.md: 1512 MHz only behind Expert Mode on mainline
- 2026-11-13-dale-message-kernel-research.md: never use the Knulli guide's `dd` offsets
- 2026-11-13-dale-decision-zram-v1x.md, 2026-11-10-dale-decision-power-management.md, 2026-11-10-claude-milestone-ram-system-design.md: ZRAM in 1.x; power management; RAM-resident design
