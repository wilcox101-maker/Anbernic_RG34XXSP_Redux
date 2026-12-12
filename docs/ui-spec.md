# UI Specification — RG34XXSP Redux Frontend (F0)

**Status**: Locked tree + draft for review  
**Grid**: 90 columns × 30 rows (8×16 bitmap font at 720×480)  
**Colours**: Background black, text white, one accent (default BIOS cyan); Settings → UI can change the text, header/footer text and window colours and the text sizes (§8b).  
Selected row = accent background bar with black text.  
**Input**: Single remap table only. Stock event codes are never hard-coded.  
**Battery temperature: no sensor.** `/sys/class/power_supply/axp2202-battery/temp` is a fixed dummy (stays 300 under load and charging; [hardware-map](hardware-map.md)). The UI shows "unknown".  
**Phase 2 note**: Root filesystem is read-only. Frontend writes only to the data partition via the platform module.

---

## 1. Locked interface tree

```
RG34XXSP Redux
│
├── Game Room
│   ├── Recently Played
│   ├── Favorites
│   └── Systems
│       ├── Arcade
│       ├── Game Boy
│       ├── Game Boy Color
│       ├── Game Boy Advance
│       ├── NES
│       ├── SNES
│       ├── Genesis / Mega Drive
│       ├── PlayStation
│       ├── Nintendo 64
│       ├── Dreamcast
│       ├── Nintendo DS
│       ├── PSP
│       ├── ...
│       └── PortMaster
│
├── Music
├── Video
├── Documents
├── File Manager
├── Apps                       (App Center: stock apps + Redux tools; decision 2026-11-13)
├── Internet
│   ├── YouTube                (if feasible, no earlier than F6)
│   └── Web browser (text)
│
├── Network
│   ├── WebUI                  (On/Off, default Off)
│   ├── SSH                    (On/Off, default Off)
│   ├── Samba                  (On/Off, default Off)
│   ├── Terminal
│   └── ...
│
├── Settings
│   ├── Audio                  (Audio Mixer, Speaker Test)
│   ├── Power & Lid
│   ├── System               (System Tools, Restart, Power Off, Boot Screen*, blanks, Stock Menu, Reset All*)
│   ├── Emulation
│   ├── UI                     (brightness, screen timeout, font, colours, text sizes; Display folded in 2026-11-17)
│   ├── Bluetooth, Input Test, Network Setup, Task Monitor   (stock terminal tools, moved from Apps 2026-11-17)
│   └── SSH, SMB (Samba)       (On/Off, stock system.cfg keys + services; security item)
│
└── Engineering Mode           (deliberate confirm required)
    ├── CPU
    ├── GPU
    ├── Thermal
    ├── Battery
    ├── Power / PMIC
    ├── Input / Remap
    ├── Display
    ├── Storage
    └── Logs
```

**Deliberate removals from stock parity** (so F3 does not treat them as missing):
- WiliWili (Bilibili client)
- Network Radio
- TV_Live

**Claude review flags incorporated**:
1. Deliberate removals recorded above.
2. YouTube marked "if feasible", no earlier than F6.
3. Engineering Mode requires deliberate confirm (hold A for 3 s, like every other hold; the owner 2026-11-17).
4. SSH / Samba / WebUI default Off. First enable requires password. No default credentials. WebUI local-network only while On.
5. ~~Top-level Network and Settings → Network open the same screen.~~ Settings → Network removed as redundant (the owner, 2026-11-12); Network is on the main menu only.

---

## 2. Screen skeleton

- Row 0: Title bar (left: screen name, right: status)
- Rows 1–28: Body (box borders on rows 1 and 28, 26 content rows inside)
- Row 29: Help bar

Status format (right-aligned to column 90): `BAT 87% CHG WIFI CPU 54C 12:34`. Fields drop from the left when a screen needs the room.

List movement: Up/Down move one row and wrap. On the Game Room lists (Systems and a system's ROMs), Left/Right move one page (the 20-row window) and stop at the first or last row instead of wrapping; the cursor keeps its row on screen. Engineering uses Left/Right for tabs; other screens leave them unused for now (for example, for changing values later).

Every mock-up is exactly 30 rows × 90 columns: title (row 0), box top border (row 1), 26 body rows, box bottom border (row 28), help bar (row 29).

---

## 3. Mock-up 1 — Main menu

**On the device the menu draws the Setup Utility frame** (the owner 2026-12-11, hard-coded; reference
ReduxOS `assets/brand/ui/menu-main.png`): a double-line frame, the centred title
`RG34XXSP Redux Setup Utility  -  <page>` (Main: the version; other screens: the breadcrumb), the
body, a two-row key legend (`A : Open`) and a one-line note. Main shows the twelve items below in
two columns of six (`►` on items that open a page); Left/Right move between the columns. Colours
come from **Settings > UI > Color Scheme** (Setup Blue default, Amber, Bronze, Green, Classic,
Custom = the colour rows), as in the Windows 3.1 Colors panel. The frame is drawn at render time
from the same 90 × 30 cells, so the mock-ups in this file (the text dump, `--dump`) are unchanged
in shape; `--shots DIR` saves what the panel shows. Header/footer/window sizes other than Default
draw the classic box below.


```
RG34XXSP Redux  v0.1-dev - dev                                      BAT 87% CHG WIFI 12:34
┌────────────────────────────────────────────────────────────────────────────────────────┐
│▓▓ Game Room                                                                            │
│   App Center                                                                           │
│   Music                                                                                │
│   Video                                                                                │
│   Documents                                                                            │
│   File Manager                                                                         │
│   Internet                                                                             │
│   Network                                                                              │
│   Settings                                                                             │
│   Engineering Mode                                                                     │
│   Restart                                                                              │
│   Power Off                                                                            │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
└────────────────────────────────────────────────────────────────────────────────────────┘
A:Select  M:Menu  Start:Search
```

## 4. Mock-up 2 — System / ROM list

ROMs come from both cards, read only: TF1 `/mnt/mmc/Roms` and TF2 `/mnt/sdcard/Roms` (skipped if no card is in). When both cards hold systems, Game Room opens a **card picker** first (`Game Room > Card`: TF1, TF2; the owner 2026-11-16, like stock) and `Game Room > TF1 > Systems` / `> TF2 > Systems` list that card only; each card's scan is cached in `/tmp` separately. With one card (or `REDUX_ROMS`) there is no picker and the same system from several roots is one merged list, sorted by name. The Loading screen shows which card a game is on. `REDUX_ROMS` overrides the roots (one path, or several joined with `:`).

```
Game Room > Systems > Game Boy Advance                              BAT 87% CHG WIFI 12:34
┌────────────────────────────────────────────────────────────────────────────────────────┐
│  Search: _                                                                             │
│                                                                                        │
│▓▓ Advance Wars                                                                         │
│   Fire Emblem                                                                          │
│   Golden Sun                                                                           │
│   Metroid Fusion                                                                       │
│   Pokemon Emerald                                                                      │
│   ...                                                                                  │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
└────────────────────────────────────────────────────────────────────────────────────────┘
A:Launch  B:Back  X:Favorite  Y:Info  Start:Search  Select:Random  Left/Right:Page
```

## 5. Mock-up 3 — Settings

```
Settings                                                            BAT 87% CHG WIFI 12:34
┌────────────────────────────────────────────────────────────────────────────────────────┐
│▓▓ Audio                                                                                │
│   Power & Lid                                                                          │
│   System                                                                               │
│   Emulation                                                                            │
│   UI                                                                                   │
│   Bluetooth                                                                            │
│   Input Test                                                                           │
│   Network Setup                                                                        │
│   Task Monitor                                                                         │
│   SSH             Off                                                                  │
│   SMB (Samba)     Off                                                                  │
│   Bluetooth Radio On                                                                   │
│   Keyboard        Off                                                                  │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
└────────────────────────────────────────────────────────────────────────────────────────┘
A:Enter  B:Back  M:Menu
```

## 6. Mock-up 4 — Engineering Mode, CPU tab

Engineering Mode is one screen with an AMI/Phoenix-style tab bar (decision 2026-11-10): CPU, GPU,
Battery, Thermal, Display, Input, Storage, Logs, System (F5), Update (build history; download and roll back to come). **Only L1/R1 switch tabs** (they wrap);
A never changes tab (the owner, 2026-11-17). The active tab is inverted in the accent colour (shown here as
`▓CPU▓`). B exits to the main menu. On the CPU tab, Up/Down pick a row and A edits it (F5 step 3); on
Logs, Left/Right pick redux.log, eng-writes.log or dmesg. Button tests are on the Input tab; Settings
has no Input row.

```
[ENGINEERING]                                                    BAT 87% CHG CPU 54C 12:34
┌────────────────────────────────────────────────────────────────────────────────────────┐
│ ▓CPU▓ GPU  Battery  Thermal  Display  Input  Storage  Logs  System  Update             │
│────────────────────────────────────────────────────────────────────────────────────────│
│▓▓Governor:     schedutil                                                               │
│  Min freq:     480 MHz                                                                 │
│  Max freq:     1512 MHz                                                                │
│  Current:      1008 MHz                                                                │
│                                                                                        │
│  Per-core:                                                                             │
│    cpu0  1008 MHz   online (always on)                                                 │
│    cpu1  1008 MHz   online                                                             │
│    cpu2  1008 MHz   online                                                             │
│    cpu3  1008 MHz   online                                                             │
│                                                                                        │
│  OPP table (read from the chip):                                                       │
│    480 / 720 / 936 / 1008 / 1104 / 1200 / 1320 / 1416 / 1512                           │
│                                                                                        │
│  Profile:      none (stock settings)                                                   │
│  Changes apply now and are lost at restart unless saved. Every change is logged.       │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
└────────────────────────────────────────────────────────────────────────────────────────┘
Up/Down:Row  A:Edit  L1/R1:Tab  B:Exit  X:Save profile  Y:Remove
```

## 7. Mock-up 5 — Engineering Mode, Battery tab

```
[ENGINEERING]                                                    BAT 87% CHG CPU 54C 12:34
┌────────────────────────────────────────────────────────────────────────────────────────┐
│  CPU  GPU ▓Battery▓ Thermal  Display  Input  Storage  Logs  System  Update             │
│────────────────────────────────────────────────────────────────────────────────────────│
│  Capacity:     87 %                                                                    │
│  Voltage:      3.92 V                                                                  │
│  Current:     -420 mA                                                                  │
│  Status:       Discharging                                                             │
│  Time left:    ~4 h 12 m   (PMIC estimate)                                             │
│  Temperature:  unknown   (no sensor: the PMIC value is a fixed dummy)                  │
│                                                                                        │
│  SoC temp:     54 C                                                                    │
│  Max seen:     54 C   (SoC, while this screen was open)                                │
│                                                                                        │
│  Stock battery-temperature protection: off (pmu_bat_temp_enable = 0).                  │
│  Redux heat guard: CPU >= 75 C for 30 s caps it at 1200 MHz until below 65 C;          │
│                    >= 90 C for 10 s saves and powers off. Charging is not touched.     │
│  Guard state:  normal                                                                  │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
└────────────────────────────────────────────────────────────────────────────────────────┘
L1/R1:Tab  B:Exit  X:Save profile  Y:Remove profile
```


## 7a. Mock-up 6 — Internet

Replaces the old "YouTube (if feasible)" item (decision 2026-11-10). Items appear only once they
work; B returns to the main menu.

```
Internet                                                            BAT 87% CHG WIFI 12:34
┌────────────────────────────────────────────────────────────────────────────────────────┐
│▓▓ YouTube (if feasible)                                                                │
│   Web browser (text)                                                                   │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
└────────────────────────────────────────────────────────────────────────────────────────┘
A:Enter  B:Back
```

---

## 7b. Mock-up 7 — Loading ROM

Wait screen drawn by `ui_busy_full` before a game or app starts: the window fills the screen (the owner,
2026-11-17), with the text centred. The title bar uses the pointer colour. No progress bar. The Wi-Fi
scan, connect, ROM scan and stock restore use the same window as a centred box (`ui_busy`).

```
┌▓▓─────────────────────────────────────Loading ROM──────────────────────────────────────┐
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                   Game    Super Mario World                                            │
│                   System  SNES                                                         │
│                   Engine  RetroArch / snes9x                                           │
│                   Card    TF1                                                          │
│                   ──────────────────────────────────────────────────                   │
│                   Starting emulator, please wait...                                    │
│                   Tip: press MENU in-game to open the RetroArch menu                   │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
│                                                                                        │
└────────────────────────────────────────────────────────────────────────────────────────┘
```

---

## 8. Settings schema (`settings.ini`)

Defaults match stock where known. Stock values come from `/mnt/mod/ctrl/configs/system.cfg` (see `docs/stock-userspace.md`); where no stock value is documented, the key is marked *unverified*. File lives on the data partition.

```ini
[display]
brightness = 128
accent = cyan            ; cyan | amber | green | white  (default BIOS cyan)          ; stock default unverified
font = vga                ; vga | spleen | unifont | thin | chunky (see "UI fonts" below)
hdmi_enabled = 0
integer_scale = 1
refresh_lock = 0

[audio]
volume = 70               ; stock default unverified
mute = 0

[input]
rumble = 1
usb_pad_autoconfig = 1
remap_file = default

[power]
power_key = 2             ; stock power.key=2
lid_action = suspend
screen_timeout = 300      ; seconds; stock default unverified
lock_on_lid = 0           ; stock power.lock=0 (1 = lid/timeout shuts down)
hdmi_power_key = suspend  ; stock: power key always suspends on HDMI
hdmi_ignore_lid = 1       ; stock power.hdmi=1: lid/timeout do nothing on HDMI

[network]
wifi_enabled = 1
bluetooth_enabled = 1     ; the owner 2026-11-17 A: on, as stock's menu starts the chip at boot (was 0)
samba = 0                 ; stock global.samba=0
ssh = 0                   ; stock global.ssh=0
webui = 0

[system]
language = en
led_boot = default        ; stock: colour files led_boot/launch/exit.cfg, values unverified
led_launch = default
led_exit = default
resume_last = 1           ; stock: always on (shutdown in-game writes /mnt/mod/.last, boot resumes it)

[emulation]
default_core = auto
shaders = 1               ; stock global.shader=1
bezels = 1                ; stock global.bezel=1
arcade_auto = 0           ; stock arcade.auto=0
vertical_arcade = 0       ; stock varcade.vertical=0
ra_hotkey = 0             ; stock ra.hotkey=0
auto_load_state = 0       ; stock global.load=0 (auto-load save state at game start)
game_notes = 0            ; stock global.spy=0 (show a ROM's .txt/.epub guide)
cheats_nds = 0
random_game = 0
per_game_overrides = 1

[performance]
profile = balanced
restore_on_exit = 1

[engineering]
battery_temp_guard = 1
charge_temp_limit = 45    ; Redux default (typical Li-ion), not stock
discharge_temp_limit = 60 ; Redux default (typical Li-ion), not stock
```

**Schema notes**
- `power_key=2` (stock default): Menu held + power = shutdown; otherwise suspend. On HDMI the power key always suspends, and with `hdmi_ignore_lid=1` the lid and screen timeout do nothing (stock `power.hdmi=1`).
- `lid_action`: `suspend` or `shutdown`.
- SSH / Samba / WebUI default Off. First enable requires password. No default credentials.
- Performance profiles are applied at launch and restored on exit.
- Battery-heat guard is always active (even in Engineering Mode). The battery temperature is a fixed dummy, so it shows "unknown"; the guard (`redux-heatguard`, F5 step 4, [decision](../notes/2026-11-16-claude-decision-f5-heat-guard.md)) watches the CPU zone: ≥ 75 °C for 30 s caps the CPU at 1200 MHz until below 65 °C, ≥ 90 °C for 10 s saves and powers off. The status bar shows `HOT` while capped.
- Remap table is external to this file.

---

## 8a. UI fonts (`display.font`)

Every font is drawn in the same 8×16 cell, so the 90 × 30 grid, every mock-up and the exit test stay
the same whichever font is chosen. Switching rebuilds one glyph texture; it costs nothing in games.
Each font must cover the box characters `┌ ─ ┐ │ └ ┘ ▓`. Missing glyphs fall back to `vga`.
Licences were checked against each font's own source (2026-11-10).

| Value | Font | Look | Licence | Source |
|---|---|---|---|---|
| `vga` (default) | VGA 8×16 | classic PC BIOS | GPL-2.0 | Linux `lib/fonts/font_8x16.c` (in use since F1) |
| `spleen` | Spleen 8×16 | clean modern terminal | BSD-2-Clause (© Frederic Cambus) | `github.com/fcambus/spleen`, `spleen-8x16.bdf` |
| `unifont` | GNU Unifont 8×16 | plain, very readable | GPL-2.0+ with font embedding exception (dual OFL-1.1) | `unifoundry.com/unifont` |
| `thin` | 7×14, centred in the 8×16 cell | lighter, airier | GPL-2.0 | Linux `lib/fonts/font_7x14.c` |
| `chunky` | Acorn 8×8, doubled in height | bold retro (Amiga/C64 feel) | GPL-2.0 | Linux `lib/fonts/font_acorn_8x8.c` |

Implementation is in **F3** (settings parity): fonts are converted by a stdlib Python tool into C
arrays at build time, keep their copyright/licence headers, and are listed in a `LICENSES` section of
`frontend/README.md`. The picker lives in Settings → UI (Settings → Display until 2026-11-17) and previews the font live.

**Built (F3, 2026-11-14):** Settings → UI row 3 (was Display row 3), `Font  < name >`, Left/Right cycles the five
fonts and the whole screen redraws in the new one; a sample line and box preview show while the row
is selected. Saved to `/mnt/data/redux/font` (one key, e.g. `spleen`). Generated tables are committed
(`frontend/src/font_extra.c`); the sources are fetched when regenerating, not kept in the repo.
Unifont lacks 16 CP437 glyphs, which come from VGA. **Not verified on the device.**

## 8b. Text sizes and colours (Settings → UI, the owner 2026-11-17, plan A)

The code and the mock-ups keep the 90 × 30 grid; only the renderer (`grid_present`) scales.

| Setting | Values | Effect |
|---|---|---|
| Header Size, Footer Size | Default, Large | title / help row twice as tall, same width |
| Window Size | Default, Large, Largest | body rows twice as tall; Largest also twice as wide (a line shows 44 characters, the rest is cut) |
| Menu Text, Header/Footer Text, Window Color | 16 VGA colours | defaults White, White, Black; menu text never equals the window colour, header/footer text is never black |

Settings → UI rows: Brightness, Screen Timeout, Font, Accent Color, Menu Text, Header/Footer Text,
Window Color, Header Size, Footer Size, Window Size, Reset Fonts (the Display menu was removed and its
three rows moved here, the owner 2026-11-17 A).

Body rows at each size: 26 (Default), 25 (one of header/footer Large), 24 (both), 13 or 12 (window
Large/Largest). Scrolling lists show 20 rows at Default, otherwise body rows minus 3. A screen whose
body content is taller than the window at the chosen sizes drops the window size first, then the
footer, then the header, for that screen only. Pop-up windows (Loading, Scanning) always draw at
Default. Saved in `/mnt/data/redux/uistyle` (`header 0`, `footer 0`, `window 0`, `text 15`,
`hftext 15`, `wincolor 0`). Reset Fonts sets the three sizes to Default; Reset All also resets the
colours. **Not verified on the device.**

## 9. F0 exit criteria
- The owner approves the five mock-ups and the settings schema.
- No contradictions with `docs/ui-brief.md` or stock documentation.
- Battery temperature: no sensor (fixed dummy, confirmed on the device 2026-11-10).
- Deliberate removals and Claude review flags are recorded.


## 9. System layout and Restart / Power Off

Settings → System, in order:

    System Tools
    Restart
    Power Off
    Boot Screen   Stock/Redux   (3 s hold: installs the Redux boot logo, or restores the saved stock one)
    <blank>                     (was Card Scripts; removed, the owner A 2026-11-16: card .sh ports always listed)
    <blank>
    <blank>
    Stock Menu
    Reset All               (3 s hold: Redux's own settings back to defaults)

The cursor never lands on a blank row. **Reset All** (built 2026-11-14, F3) opens a confirm; a 3 s hold of A puts Redux's own settings in /mnt/data/redux/ back to defaults: colours (BIOS cyan), brightness (level 5, applied at once), screen timeout (5 min), font (VGA), and the saved volume (forgotten; the current level stays until the next start, then stock's level applies). It removes those files by name, nothing else in the folder. It never touches ROMs, saves, BIOS, Wi-Fi profiles, stock settings or the **Boot Screen** marker (that records what is on the boot partition; use Boot Screen to change it). **Not verified on the device.**

Restart and Power Off each open a confirm screen. Hold A for 3 seconds (HOLD_DESTRUCT_MS) to run. A tap that releases before 3 s stays on the confirm and resets the hold bar; nothing runs. Only B or another button leaves. The hold bar is the same as Stock Menu.

Restart runs `sync && reboot`. Power Off runs `sync && poweroff`. Desktop builds do not run either command; a test hook logs the command instead. Neither writes to /mnt/mmc.

    Restart                                                             BAT 87% CHG WIFI 12:34
      Runs sync, then reboot.
      Hold A for 3 seconds. Release, or any other button, cancels.
      [                                        ]
    Hold A 3s:Restart  B:Cancel

    Power Off                                                           BAT 87% CHG WIFI 12:34
      Runs sync, then poweroff.
      Hold A for 3 seconds. Release, or any other button, cancels.
      [                                        ]
    Hold A 3s:Power Off  B:Cancel

Not run on the device yet. The owner merges this one and checks that Restart returns to Redux and Power Off powers the unit off.
