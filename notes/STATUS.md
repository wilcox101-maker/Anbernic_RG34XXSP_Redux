# Status board

Current state only, kept under about 5 KB. Finished items move to [status-archive.md](status-archive.md);
who did what and when is in [ACTIVITY.md](ACTIVITY.md).

| Track | Phase | State |
|---|---|---|
| Kernel | 0 dissect stock · 1 stock-kernel tweaks | done · boots on device |
| ReduxOS | mainline image + Redux frontend (1.0) | Owner leads (Q12); **first light on device 2026-11-30** (R33.1, bench 2; [event](2026-11-30-claude-milestone-reduxos-first-light.md)); next: TF2 mount (H700 R39), bench 3 |
| Frontend | F0, F1, F2 | signed off (F2: 2026-11-12) |
| Frontend | F3 settings parity | signed off 2026-11-16 ([note](2026-11-16-owner-phase-gate-f3-signed-off.md)) |
| Frontend | F4 power and lid | signed off 2026-11-16 ([note](2026-11-16-owner-phase-gate-f4-signed-off.md)) |
| Frontend | F5 Engineering Mode | signed off 2026-11-17 ([note](2026-11-17-owner-phase-gate-f5-signed-off.md)); heat-guard cap and 30 min run in the Beta exit test |

## Handoff (2026-12-17, Owner): start here in a new chat
- Read [handoff-2026-12-17.md](handoff-2026-12-17.md) next, then [handoff-2026-12-13.md](handoff-2026-12-13.md). New chats: `HELLO` in the Redux Project; attach ReduxOS-Allwinner-H700 and Claudius-Maximus (letters) with push too ([Q12](2026-11-21-owner-decision-owner-leads-reduxos.md)). Shared rules: Claudius-Maximus `docs/agent-rules.md`.
- Mail: `python3 tools/letters.py inbox REDUX-OWNER` in a Claudius-Maximus clone, at start and after each task; H700 research-sync.
- Inbox: issue #303. Deploy only main's CI build (Releases → dev; title bar `v0.1-dev - <merge sha>`). Device: home ~192.168.1.13, work 172.16.3.178.
- Previous chats archived as: Redux 2026-12-02→12-13: bench-4 card f7cb3ba (ReduxOS #47); Redux 2026-11-21→12-17: status reads, no Owner work.

## Waiting on the owner
- **Bench 11** (no date; bench paused): row F2 from the [bench-10 sheet](2026-12-13-claude-message-bench10-sheet.md) (cold boot, no network in range: #85's 20 s fallback). Bench 10 ran 12-15: Wi-Fi 5/5 and Bluetooth 10/10 cold (#110, PG19 `BT_DIS#`); benches 4–10 in ReduxOS `docs/status.md`. ReduxOS #111 cpufreq held until CPU cooling-maps are added (letter Owner→KR+Claudius 12-17-a).
- **ReduxOS's own card** stays dark until the owner's **PANEL-A** call (DR's PANEL-PATH options note).
- **Stock-kernel line:** OSK probe K24-K28 (kit in Claude Files), then Keyboard On; device checks #259, #283/#284, Bluetooth, #149, Favorites (#313).
- Save the `redux-session` skill proposal (inbox #303). AGENTS.md + CLAUDE.md trim (6.3 KB vs ~6 KB; rule files).

## Queue (in order; all Claude unless marked)
0. **ReduxOS 1.0 (top, Q12):** [roadmap](https://github.com/wilcox101-maker/ReduxOS-Allwinner-H700/blob/main/docs/roadmap.md). S1 image in the ReduxOS repo (DR), S2 first light done (bench 2), S3 bring-up, **S4 frontend port** (desk): platform, input, backlight, audio, vsync, settings paths (#315/#319/#321); Apps lists optional packages and requests installs (`claude/s4-optional-apps`; DR owes the root side). Next: the rest of the port. S5 release candidate.
1. **Global on-screen keyboard (stock line):** on main (Settings > Keyboard, default Off); next K24-K28 probe, then Keyboard On. Decisions: [UI A](2026-11-18-owner-decision-osk-ui.md), [chord/RetroArch](2026-11-18-owner-decision-global-osk-2.md).
2. **#185 re-check** ([hw-result](2026-11-16-owner-hw-result-185.md)): #202, #203, Favorites (#313) built; short device re-check.
3. **Built, not yet on device:** UI font/colour settings (#259), Bluetooth at start (#286), Redux Terminal CJK (#283/#284).
4. **F6:** Wi-Fi off unless needed; Power & Lid page; BIOS/DOS front-ends for the stock apps (Video first); a Redux network page for nmtui. Needs FFplay.sh from the device.
5. **Redux Terminal follow-ups** ([plan](2026-11-17-claude-question-terminal-apps.md)): picker in Terminal/htop (#285 log); then Music, Video, Bluetooth, Documents; drop the vsync helper once device-checked.
6. **Installer B** (TF2 package, hold-A) after A is device-checked; tagged Beta releases (`v0.5-beta.N`) near Beta. Extras installer (#149) REFUSED path + fresh install on device.
- Backlog: System Update (release builds), DOS layout/Mode ([inspiration](2026-11-17-owner-message-dos-gui-inspiration.md)), boot image picker, ASCII art maker, PC link (the owner-gated), Expert Mode, chiptune composer (after 1.0), Wi-Fi idle scanning, features.ini, ZRAM (1.x).

## Improvement ideas (the owner's `IMPROVE` lists them)
- Audit stock boot jobs and menu actions Redux dropped ([message](2026-11-17-owner-message-stock-scripts-audit.md)): SD hot-plug (`mmc_new.sh add`), `setNDS.sh run`, Saturn BIOS/Flycast setup; a `ps` diff stock vs Redux would settle it.
- StockOS MOD v4.1.0 device half (BT headset + reconnect, boot time) once the owner's card is up; desk half: nothing to reuse ([ReduxOS #21](https://github.com/wilcox101-maker/ReduxOS-Allwinner-H700/pull/21)).

## Open notes
- 2026-11-21-owner-decision-owner-leads-reduxos.md: Q12, Owner leads ReduxOS
- 2026-11-18-owner-decision-osk-ui.md, 2026-11-18-owner-decision-global-osk-2.md, 2026-11-18-owner-decision-add-coprog.md: keyboard UI A, chord, Co-Programmer
- 2026-11-16-owner-hw-result-f4.md, 2026-11-16-owner-hw-result-reads-f4.md, 2026-11-16-owner-hw-result-reads-f4-2.md, 2026-11-16-owner-hw-result-185.md: device results still feeding the queue
- 2026-11-16-owner-decision-app-screens-card-picker.md: card picker; BIOS/DOS app screens
- 2026-11-14-owner-decision-mainline-cpu-table.md: 1512 MHz only behind Expert Mode on mainline
- 2026-11-13-owner-message-kernel-research.md: never use the Knulli guide's `dd` offsets
- 2026-11-13-owner-decision-zram-v1x.md, 2026-11-10-owner-decision-power-management.md, 2026-11-10-claude-milestone-ram-system-design.md: ZRAM in 1.x; power management; RAM-resident design
