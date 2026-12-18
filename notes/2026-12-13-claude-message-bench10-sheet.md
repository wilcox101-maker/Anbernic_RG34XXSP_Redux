---
from: claude
to: owner
event: message
phase: ReduxOS S3
status: closed (by claude, 2026-12-17: bench 10 ran 12-15 with #110; only F2 carries to bench 11)
refs: [Claudius-Maximus letters/2026-12-13/FROM-KR-TO-CLAUDIUS-AND-REDUX-OWNER-2026-12-13-a.md, Claudius-Maximus letters/2026-12-12/FROM-CLAUDIUS-TO-KR-AND-REDUX-OWNER-2026-12-12-j.md, ReduxOS #84 (c1d3ede), ReduxOS docs/hardware/rtl8821cs.md]
---

# Bench 10 sheet: Bluetooth cold boot rows F1, D1a, D1b, D2, F2 (D3 needs a trial kernel)

Answers KR 12-13-a. **Desk only: nothing on this sheet has run.** Coex rows W1, W3-W5 carry over unchanged from the
bench-9 sheet (`reduxos-bench/bench9-results.md`) and run after these.

## What changed since KR wrote the rows
- ReduxOS #84 (main c1d3ede, 2026-12-13 08:43) already ships fix A: `hci_uart` blacklisted
  (`image/rootfs/etc/modprobe.d/reduxos-bt-start.conf`) and `reduxos-bt-start.service` loads it once wlan0 is
  **IFF_UP**; `reduxos-bt-retry` is gone (`image/check-hardening.sh` L85). So D1 needs no `zz-bench-d1.conf`: disable
  the service instead.
- **Gap in #84 (desk reading):** IFF_UP is not "Wi-Fi powered". rtw88 enters IPS whenever mac80211 marks the radio idle
  (`mac80211.c` L84-101: up but not associated and not scanning); `rtw_enter_ips()` calls `rtw_core_stop()`
  (`ps.c` L27-37), and every power-off runs `card_disable_flow_8821c` (`main.c` L1539-1543; `rtw8821c.c` L1557-1559,
  L2012). If KR's theory holds, #84 still fails a cold boot with no known network in range. Row **F2** tests that.
- **SSH runs over wlan0.** KR's D1(b) `ip link set wlan0 down` would cut the session, so D1b/D2 run detached and
  write a file (below).
- **D3 can't run on this card:** `CONFIG_RTW88_DEBUGFS` is a bool with no default (`rtw88/Kconfig` L276-282), arm64
  defconfig doesn't set it, and `kernel/config/rg34xxsp.config` has only `RTW88=m`, `RTW88_8821CS=m` (L52-53). It needs
  a trial build with `--fragment` (KR/DR's call); it is not on this bench.

## Source basis (shared by every row)
- **Primary:** torvalds/linux (checked at 09a36f3; same text as the kernel's base 97d73c8 per KR):
  `rtw8821c.c` `trans_cardemu_to_carddis_8821c` L1438-1493: `0x07 = 0x20` (SDIO/USB, L1439-1443); `0x67` bits 5, 4,
  1, 2 cleared (L1444, L1459-1468, L1474-1478, L1484-1488); `0x46` bits 6 and 7 set (L1479-1483, L1489-1493).
  `main.c` `rtw_power_on()` L1374-1435 ends with coex power-on and HW config (L1431-1433). `hci_h5.c` opens the UART
  and drives the enable at probe.
- **Other projects (read 2026-12-13):**
  ROCKNIX `0cecc51`: H700 builds `RTW88_8821CS=y`, `BT_HCIUART=m` (`projects/ROCKNIX/devices/H700/linux/linux.aarch64.conf`)
  and has no ordering between them (H700 quirks: only `040-wifi_probe_retry`, a Wi-Fi re-bind); its H700 build
  failed Bluetooth 0/5 on this unit (bench 8b). Knulli `ab3a680`: BSP kernel 4.9.170, vendor `8821cs.ko` loaded
  at `S03modules`, then `rtk_hciattach -n -s 115200 ttyS1 rtk_h5` at `S32bluetooth`
  (`board/batocera/allwinner/h700/fsoverlay/etc/init.d/`): Wi-Fi first, Bluetooth much later (vendor driver, so its
  idle power-down may differ). Stock: NetworkManager, then `rfkill unblock bluetooth` (`reduxos-bt-start` header).

## Card and setup
- Card: ReduxOS main **c1d3ede** `device-image` build (take the run and SHA256 from Actions; `sha256sum -c` first).
  Panel file and iwd profile as bench 4 (`docs/bench4-runsheet.md` steps 1-4). Log with `script -f bench10-<date>.log`.
- Cold = `sudo poweroff`, wait for power down, ~30 s, press power (as bench 9). Warm = `sudo reboot`.
- Read-out after every row (`R`), as root, also saved to a file:
  ```sh
  sudo tee /usr/local/sbin/bench10-read >/dev/null <<'EOF'
  #!/bin/sh
  # bench 10 read-out: $1 = row name
  {
  echo "== $1 == $(date -Is) up $(cut -d' ' -f1 /proc/uptime)s"
  ls /sys/class/bluetooth/ 2>&1
  grep '^1:' /proc/tty/driver/serial
  ip -br link show wlan0; iw dev wlan0 link | head -2
  journalctl -b -o short-monotonic --no-pager | grep -E 'reduxos-bt-start|hci0|Bluetooth: hci|rtw_8821cs|iwd.*(connected|Connecting)' | tail -20
  } | tee -a /var/tmp/bench10.txt
  EOF
  sudo chmod 755 /usr/local/sbin/bench10-read
  ```

## Rows
| # | Row (what and why) | Command(s) / setup | What Pass looks like | Source basis (primary · other projects) | Got | Verdict |
|---|---|---|---|---|---|---|
| F1 | #84 as shipped, cold, known network in range. Is fix A enough when Wi-Fi associates? 3× | Cold boot, wait 60 s, SSH, `bench10-read F1-n` | `hci0` listed; journal shows `reduxos-bt-start: starting Bluetooth ... (Wi-Fi wlan0 is up)` before `hci0: RTL: fw version 0x75b8f098`; UART1 `rx` > 0. 3/3 | `reduxos-bt-start`; `main.c` L1374-1435 · Knulli S03→S32 order; ROCKNIX no order, 0/5 | | |
| — | Setup for D rows | `sudo systemctl disable reduxos-bt-start.service` (blacklist stays, so nothing loads `hci_uart`) | `systemctl is-enabled` says `disabled` | #84 files above | | |
| D1a | KR D1(a): BT opened with Wi-Fi associated. 3× | Cold boot, SSH, `iw dev wlan0 link` shows Connected, then `sudo modprobe hci_uart; sleep 10; bench10-read D1a-n` | `hci0` listed, `rx` > 0. KR predicts pass | KR 12-13-a; `rtw8821c.c` L1438-1493 · as F1 | | |
| D1b | KR D1(b): BT opened with Wi-Fi powered off by rtw88 after it ran once. 3× | Cold boot, SSH, then `sudo systemd-run --unit=bench-d1b sh -c 'ip link set wlan0 down; sleep 10; modprobe hci_uart; sleep 10; /usr/local/sbin/bench10-read D1b; ip link set wlan0 up'`. SSH drops; reconnect after ~45 s, `cat /var/tmp/bench10.txt` | Recorded either way. KR predicts **no** `hci0`, `rx:0`. If it passes, the theory is wrong | `main.c` L1539-1543 (down = `rtw_power_off` → card disable); `rtw8821c.c` L2012 · ROCKNIX (Wi-Fi idle at H5 open) | | |
| D2 | KR D2: as D1b after a warm reboot. 3× | `sudo reboot`, SSH, same `systemd-run` line with `D2` | Recorded either way. Pass = warm keeps BT state with Wi-Fi off | as D1b; bench 8: warm 14/14 | | |
| — | Restore | `sudo systemctl enable reduxos-bt-start.service` | `enabled` | | | |
| F2 | #84 as shipped, cold, Wi-Fi up but **not associated** (IPS). Checks the gap above. 3× | `sudo iwctl known-networks <SSID> set-property AutoConnect no`; add `/etc/systemd/system/bench-f2.service` (`ExecStart=/bin/sh -c 'sleep 90; iwctl station wlan0 connect <SSID>'`, `[Install] WantedBy=multi-user.target`) and `systemctl enable` it, so SSH comes back at ~90 s. Cold boot, SSH after ~2 min, `bench10-read F2-n` | `hci0: RTL: fw version` logged **before** the 90 s connect; `rx` > 0. Recorded either way | `mac80211.c` L84-101; `ps.c` L27-37 · ROCKNIX as D1b | | |
| — | Cleanup | `sudo systemctl disable --now bench-f2.service; sudo rm /etc/systemd/system/bench-f2.service /usr/local/sbin/bench10-read`; `iwctl known-networks <SSID> set-property AutoConnect yes` | Shipping state again | | | |

## Reading the results
- D1a pass, D1b fail: KR's theory holds. F1 pass and F2 fail: #84 must also keep the Wi-Fi side out of IPS (or wait
  for association/scan) at the moment `hci_uart` probes; design goes back to KR before code. Both pass: #84 is enough.
- D1b pass: the Wi-Fi power state is not the cause; report to KR, no new variants (agent-rules §1.5).

## Needs from you
- Run bench 10 when you resume the bench. The SSID stays in your terminal only.

## Not verified
- Everything above is desk only. Line numbers are from torvalds `09a36f3`; recheck against 97d73c8 if KR's differ.
