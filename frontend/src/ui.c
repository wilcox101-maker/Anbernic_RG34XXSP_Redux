/* Screens and navigation. Engineering is one screen with a tab bar.
   B goes back one level via a small stack. Internet is a sub-menu. */
#include "ui.h"
#include "statedir.h"
#include "uistyle.h"
#include "pkgs.h"
#include "netsvc.h"
#include "btchip.h"
#include "oskd.h"
#include "grid.h"
#include "platform.h"
#include "launcher.h"
#include "systems.h"
#include "romscan.h"
#include "favorites.h"
#include "wifi.h"
#include "stockmenu.h"
#include "power.h"
#include "volume.h"
#include "brightness.h"
#include "devset.h"
#include "screentimeout.h"
#include "font.h"
#include "sysinfo.h"
#include "apps.h"
#include "bootscreen.h"
#include "term.h"
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <errno.h>

#define HOLD_TO_ENTER_MS 3000   /* Engineering Mode: hold A this long (the owner 2026-11-17: 3 s, like every other hold) */
#define HOLD_DESTRUCT_MS 3000   /* destructive confirms: Stock Menu, and later Restart / Power Off */
#define IDLE_WAIT_MS     1000   /* wake once a second so the clock can roll over */
#define HOLD_WAIT_MS     50     /* smooth progress bar while A is held */
#define BACK_MAX 8              /* back stack depth; deeper than any menu we have */

/* Main menu = the Setup Utility (the owner 2026-12-11, ReduxOS assets/brand/ui/menu-main.png): two columns
   of six, the left column first. Restart and Power Off open their hold-to-confirm screens. */
static const char *main_items[] = {
    "Game Room", "App Center", "Music", "Video", "Documents", "File Manager",
    "Internet", "Network", "Settings", "Engineering Mode", "Restart", "Power Off"
};
enum { MAIN_GAME_ROOM = 0, MAIN_APPS = 1, MAIN_MUSIC = 2, MAIN_VIDEO = 3, MAIN_DOCUMENTS = 4,
       MAIN_FILES = 5, MAIN_INTERNET = 6, MAIN_NETWORK = 7, MAIN_SETTINGS = 8, MAIN_ENGINEERING = 9,
       MAIN_RESTART = 10, MAIN_POWEROFF = 11, MAIN_LEFT_ROWS = 6 };
/* The note line under the legend, one per main item. */
static const char *main_notes[] = {
    "Browse and launch games from TF1 and TF2...", "Stock apps, ports and Redux tools...",
    "Play music from the cards...", "Play videos from the cards...", "Read documents and ebooks...",
    "Browse files on both cards...", "Web, downloads and online tools...", "Wi-Fi networks and connection...",
    "Audio, power, system, UI and services...", "Live CPU, battery and thermal read-outs (hold A)...",
    "Restart the device (hold A)...", "Power the device off (hold A)...",
};

/* ROM names come from romscan (read-only). The desktop fixture recreates the
   five F0 names so this screen still matches the mock-up. */
static const char *settings_items[] = {
    "Audio", "Power & Lid", "System", "Emulation", "UI",
    "Bluetooth", "Input Test", "Network Setup", "Task Monitor", "SSH", "SMB (Samba)", "Bluetooth Radio", "Keyboard",
#ifdef REDUX_PLATFORM_MAINLINE
    "Device",  /* Row 13, ReduxOS only: root-side settings through the request path (devset.h) */
    "Owner Access"   /* Row 14, ReduxOS only: sets the owner's sudo password, warning first (the owner 2026-12-14) */
#endif
};
/* Settings rows 9-10: SSH and SMB on/off, the stock system.cfg way (the owner 2026-11-17 A).
   Row 11: the Bluetooth chip init at start, on by default (the owner 2026-11-17 A, btchip.h).
   Row 12: the global on-screen keyboard (Menu + Select over apps), off by default (oskd.h). */
enum { SETTINGS_SSH = 9, SETTINGS_SMB = 10, SETTINGS_BT_RADIO = 11, SETTINGS_OSK = 12 };
/* Settings rows 5-8 open stock terminal tools (moved from Apps, the owner 2026-11-17 11:49). */
static const int settings_app[] = { -1, -1, -1, -1, -1, APP_BLUETOOTH, APP_INPUT_TEST, APP_NETWORK, APP_TOP, -1, -1, -1, -1, -1, APP_OWNER };
enum { SETTINGS_DEVICE = 13 };
static const char *audio_items[] = { "Audio Mixer", "Speaker Test" };
static const int audio_app[] = { APP_MIXER, APP_SPEAKER_TEST };
/* No Input row: button tests live on the Engineering Input tab (the owner, 2026-11-17). */
/* No Display row: Brightness, Screen Timeout and Font live in Settings > UI (the owner, 2026-11-17 A). */
enum { SETTINGS_AUDIO = 0, SETTINGS_SYSTEM = 2, SETTINGS_UI = 4 };   /* Network lives on the main menu only (the owner, 2026-11-12) */
enum { SYSTEM_STOCK = 0, SYSTEM_TOOLS = 1, SYSTEM_RESTART = 2, SYSTEM_POWEROFF = 3, SYSTEM_BOOT = 5, SYSTEM_RESET = 6, SYSTEM_PACKAGES = 7 };
typedef struct { const char *label; int selectable; int action; } system_row_t;
static const system_row_t system_rows[] = {
    { "System Tools",         1, SYSTEM_TOOLS },
    { "Restart",              1, SYSTEM_RESTART },
    { "Power Off",            1, SYSTEM_POWEROFF },
    { "Boot Screen",          1, SYSTEM_BOOT },      /* label gets Stock/Redux when drawn */
    { "",                     0, -1 },               /* was Card Scripts (removed, the owner A 2026-11-16) */
    { "",                     0, -1 },
    { "Packages",             1, SYSTEM_PACKAGES },  /* apt install/remove (the owner 2026-11-17 A) */
    { "Stock Menu",           1, SYSTEM_STOCK },
    { "Reset All",            1, SYSTEM_RESET }
};
#define N_SYSTEM_ROWS ((int)(sizeof system_rows / sizeof system_rows[0]))
static int system_selectable(int i) {
    return i >= 0 && i < N_SYSTEM_ROWS && system_rows[i].selectable;
}
static const char *internet_items[] = {
    "YouTube (if feasible)", "Web browser (text)"
};
static const char *eng_tabs[] = { "CPU", "GPU", "Battery", "Thermal", "Display", "Input", "Storage", "Logs", "System", "Update" };
#define COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))

static screen_t screen;
static eng_tab_t eng_tab;
static char eng_msg[GRID_COLS];   /* result of the last X/Y on Engineering */
/* CPU tab controls (F5 step 3): rows Governor, Min, Max, cpu1, cpu2, cpu3. */
enum { ENG_ROW_GOV = 0, ENG_ROW_MIN, ENG_ROW_MAX, ENG_ROW_CPU1, ENG_ROW_CPU2, ENG_ROW_CPU3, ENG_ROW_COUNT };
static int eng_row, eng_editing, eng_pick;   /* eng_pick: index into the governor or OPP list */
static char upd_sha[16];                     /* Update: the build waiting to be installed */
static int upd_row;                          /* Update tab: 0 = check for update, 1.. = history rows */
static int upd_rollback;
static int pkg_index, pkg_remove;            /* Packages: the package and action waiting for the hold */                     /* the confirm screen is a roll-back */
static int eng_log_src;                      /* Logs tab: 0 redux.log, 1 eng-writes.log, 2 dmesg */
/* Input tab (F5 step 5b): which logical buttons are held, and the last events. */
#define IN_LOG 8
static uint8_t in_held[LB_COUNT];
static char in_log[IN_LOG][32];
static int in_log_n;
/* Storage tab: last fsck -n result per mount (F5 Q3 A: check only, never repairs). */
static int fsck_rc[ENG_MAX_MOUNTS], fsck_done;

static const char *lb_name(logical_button_t b) {
    static const char *n[LB_COUNT] = { "?", "Up", "Down", "Left", "Right", "A", "B", "X", "Y", "L1", "R1",
                                       "Menu", "Start", "Select", "Vol+", "Vol-", "L2", "R2", "L3", "R3" };
    return (b > 0 && b < LB_COUNT) ? n[b] : "?";
}

static void input_record(logical_button_t btn, int pressed, uint32_t now_ms) {
    if (btn <= LB_NONE || btn >= LB_COUNT) return;
    in_held[btn] = pressed ? 1 : 0;
    memmove(in_log[1], in_log[0], sizeof in_log[0] * (IN_LOG - 1));
    snprintf(in_log[0], sizeof in_log[0], "%-6s %-4s  t=%u ms", lb_name(btn), pressed ? "down" : "up",
             (unsigned)now_ms);
    if (in_log_n < IN_LOG) in_log_n++;
}
static int selected;
static int scroll;
static int sys_index;
static int dirty;
static int should_exit;
static int key_row;
static int key_col;
static int key_shift;
static int key_sym;
static int wifi_pick;
static char wifi_pass[64];
static int wifi_pass_len;
static char wifi_msg[48];
static char wifi_result_ssid[WIFI_SSID_MAX];
static int wifi_result_ok;
static char wifi_retry[64];
static char stock_msg[80];
static char apps_msg[96];
static char fav_msg[80];   /* ROM list and Favorites: result of the last X */

/* Colour presets (docs/ui-brief.md section 3). Default VGA Red (THEME_DEFAULT). Saved to THEME_PATH. */
#ifdef REDUX_STATE_DIR
#define THEME_PATH REDUX_STATE_DIR "/theme"
#else
#define THEME_PATH "/tmp/redux.theme"
#endif
typedef struct { const char *name; uint8_t r, g, b; } theme_preset_t;
/* The first four keep their saved index. Then the 16 standard VGA text-mode colours (the owner 2026-11-17),
   without black: a black accent on the black background would hide the pointer and the bars. */
static const theme_preset_t presets[] = {
    { "BIOS cyan", 0, 255, 255 },
    { "Amber",     255, 176, 0 },
    { "Green",     0, 255, 0 },
    { "White",     255, 255, 255 },
    { "VGA Blue",          0,   0, 170 }, { "VGA Green",         0, 170,   0 },
    { "VGA Cyan",          0, 170, 170 }, { "VGA Red",         170,   0,   0 },
    { "VGA Magenta",     170,   0, 170 }, { "VGA Brown",       170,  85,   0 },
    { "VGA Light Gray",  170, 170, 170 }, { "VGA Dark Gray",    85,  85,  85 },
    { "VGA Light Blue",   85,  85, 255 }, { "VGA Light Green",  85, 255,  85 },
    { "VGA Light Cyan",   85, 255, 255 }, { "VGA Light Red",   255,  85,  85 },
    { "VGA Light Magenta", 255, 85, 255 }, { "VGA Yellow",      255, 255,  85 },
    { "VGA White",       255, 255, 255 },
};
#define N_PRESETS ((int)(sizeof(presets) / sizeof(presets[0])))
static int theme_index;
#define THEME_DEFAULT 7   /* VGA Red: the Setup Utility's selection bar (the owner 2026-12-11) */

/* Settings > UI page (the owner 2026-11-17, plan A; Display folded in, the owner A 11:44).
   Rows 4-9 are uistyle items. */
enum { UI_ROW_BRIGHT = 0, UI_ROW_TIMEOUT = 1, UI_ROW_FONT = 2, UI_ROW_ACCENT = 3,
       UI_ROW_STYLE0 = 4, UI_ROW_STYLE9 = 9, UI_ROW_RESET = 10, UI_ROW_SCHEME = 11, UI_ROWS = 12 };
static const int ui_row_item[UI_ROWS] = { -1, -1, -1, -1, UIS_TEXT, UIS_HFTEXT, UIS_WINCOLOR,
                                          UIS_HEADER, UIS_FOOTER, UIS_WINDOW, -1, -1 };
static const char *const ui_row_label[UI_ROWS] = {
    "Brightness", "Screen Timeout", "Font", "Accent Color", "Menu Text", "Header/Footer Text",
    "Window Color", "Header Size", "Footer Size", "Window Size", "Reset Fonts", "Color Scheme" };

/* Colour schemes, as in the Windows 3.1 Colors panel (the owner 2026-12-11): one pick sets the menu text,
   the frame/title, the window and the selection bar. Custom = the rows above (Accent Color, Menu Text,
   Header/Footer Text, Window Color); changing one of those rows switches to Custom. Saved as the second
   number in THEME_PATH; a theme file from before schemes (one number) means Custom, so a saved look stays. */
typedef struct { const char *name; uint8_t text[3], hf[3], win[3], bar[3]; } scheme_t;
static const scheme_t schemes[] = {
    { "Setup Blue", { 255, 255,  85 }, { 255, 255, 255 }, {   0,   0, 170 }, { 170,   0,   0 } },
    { "Amber",      { 255, 176,   0 }, { 255, 176,   0 }, {  20,  10,   0 }, { 255, 176,   0 } },
    { "Bronze",     { 235, 235, 235 }, { 205, 127,  50 }, {  10,  11,  12 }, { 255, 119,  51 } },
    { "Green",      {  85, 255,  85 }, {   0, 170,   0 }, {   0,   0,   0 }, {   0, 170,   0 } },
    { "Classic",    { 255, 255, 255 }, { 255, 255, 255 }, {   0,   0,   0 }, {   0, 255, 255 } },
    { "Custom",     { 0 }, { 0 }, { 0 }, { 0 } },
};
#define N_SCHEMES ((int)(sizeof schemes / sizeof schemes[0]))
#define SCHEME_CUSTOM (N_SCHEMES - 1)
static int scheme_index;   /* 0 = Setup Blue */

/* Push the scheme's colours to the grid (Custom: uistyle and the accent preset). */
static void scheme_colors(void);
static char ui_msg[80];

static void theme_apply(int i) {
    if (i < 0 || i >= N_PRESETS) i = THEME_DEFAULT;
    theme_index = i;
    grid_set_accent(presets[i].r, presets[i].g, presets[i].b);
}

static void scheme_colors(void) {
    if (scheme_index == SCHEME_CUSTOM) { uistyle_apply(); theme_apply(theme_index); return; }
    const scheme_t *c = &schemes[scheme_index];
    grid_set_colors(c->text[0], c->text[1], c->text[2], c->hf[0], c->hf[1], c->hf[2],
                    c->win[0], c->win[1], c->win[2]);
    grid_set_accent(c->bar[0], c->bar[1], c->bar[2]);
}

static void theme_save(void) {
#ifdef REDUX_STATE_DIR
    if (mkdir(REDUX_STATE_DIR, 0755) != 0 && errno != EEXIST) return;
#endif
    FILE *f = fopen(THEME_PATH, "w");
    if (!f) return;
    fprintf(f, "%d\n%d\n", theme_index, scheme_index);
    fclose(f);
}

static void theme_load(void) {
    FILE *f = fopen(THEME_PATH, "r");
    int i = THEME_DEFAULT;
    scheme_index = 0;
    if (f) {
        if (fscanf(f, "%d", &i) != 1) i = THEME_DEFAULT;
        if (fscanf(f, "%d", &scheme_index) != 1 || scheme_index < 0 || scheme_index >= N_SCHEMES)
            scheme_index = SCHEME_CUSTOM;
        fclose(f);
    }
    theme_apply(i);
}

/* Reset All (docs/ui-spec.md section 9): Redux's own settings in /mnt/data/redux/ back to their
   defaults, file by file. Not touched: ROMs, saves, BIOS, Wi-Fi profiles, stock settings, and the
   Boot Screen marker (it records what is on the boot partition, so resetting it would make Redux
   misreport the logo; Settings > System > Boot Screen changes that). */
static void reset_all(void) {
    remove(THEME_PATH);
    scheme_index = 0;
    theme_apply(THEME_DEFAULT);
    uistyle_reset();         /* text sizes and the three colours */
    brightness_reset();      /* back to the default level, applied: never dark */
    volume_reset();          /* saved level forgotten; current level kept until restart */
    screentimeout_reset();
    font_reset();
}

static int stock_started;
static uint32_t a_down_at;
static uint32_t vol_until;   /* show VOL nn until this time */
/* ReduxOS: the OS owns Vol and Menu+Vol (triggerhappy: reduxos-vol.sh, redux-brightness, ReduxOS PR 91)
   and reads the keys beside us, so the menu must not step them too (double steps). M then acts on
   release, and only if no other button was pressed while it was held (M used as a modifier). */
static int os_hotkeys;
static int menu_tap;          /* M is down and still a plain tap */
static int menu_down;
static uint32_t reread_until; /* re-read the brightness file until then (the OS tool writes it) */
void ui_set_os_hotkeys(int on) { os_hotkeys = on; menu_tap = menu_down = 0; reread_until = 0; }
static uint32_t hold_ms;
static char last_clock[8];
static screen_t back_stack[BACK_MAX];
static int back_top;

static void push_back(screen_t from) {
    if (back_top < BACK_MAX) back_stack[back_top++] = from;
}

static void go(screen_t s) {
    push_back(screen);
    screen = s; selected = 0; scroll = 0; a_down_at = 0; hold_ms = 0; dirty = 1;
}

static void back(void) {
    if (back_top > 0) screen = back_stack[--back_top];
    else screen = SCREEN_MAIN;
    selected = 0; scroll = 0; a_down_at = 0; hold_ms = 0; dirty = 1;
}

/* Replace the current screen without remembering it (the confirm screen is not a place to go back to). */
static void go_replace(screen_t s) {
    screen = s; selected = 0; scroll = 0; a_down_at = 0; hold_ms = 0; dirty = 1;
}

static void clamp_scroll(void);

/* Rows a scrolling list shows: 20 at Default sizes, fewer when Settings > UI makes text taller,
   leaving room for the lines above and below the list (search line, "...", messages). */
static int list_window(void) {
    int cap = grid_body_capacity();
    int w = cap >= BODY_ROWS ? ROM_LIST_WINDOW : cap - 3;
    if (w > ROM_LIST_WINDOW) w = ROM_LIST_WINDOW;
    return w < 3 ? 3 : w;
}
static int resume_load(void);

static void (*present_one)(void);
static char last_busy[80];

void ui_set_present(void (*fn)(void)) { present_one = fn; }
const char *ui_last_busy(void) { return last_busy; }

static void box_char(int col, int row, const char *ch) { grid_puts(col, row, ch, 0); }

/* full = 1: the window fills the screen (game and app launches, the owner 2026-11-17); 0: a centred box. */
static void busy_draw(const char *title, const char *detail, int full) {
    char store[8][88];
    int n = 0, saw_wait = 0;
    if (!title) title = "";
    snprintf(last_busy, sizeof last_busy, "%s", title);
    if (detail && detail[0]) {
        const char *p = detail;
        while (n < 8) {
            const char *nl = strchr(p, '\n');
            size_t len = nl ? (size_t)(nl - p) : strlen(p);
            if (len > 80) len = 80;
            memcpy(store[n], p, len);
            store[n][len] = '\0';
            if (strstr(store[n], "wait")) saw_wait = 1;
            n++;
            if (!nl) break;
            p = nl + 1;
            if (!*p && nl) break;
        }
    }
    if (!saw_wait && n < 8) snprintf(store[n++], sizeof store[0], "Please wait...");

    int text_max = (int)strlen(title);
    for (int i = 0; i < n; i++) {
        int L = (int)strlen(store[i]);
        if (L > text_max) text_max = L;
    }
    int inner = text_max + 2;          /* one space of padding on each side */
    if (inner < 24) inner = 24;
    if (inner > GRID_COLS - 6) inner = GRID_COLS - 6;
    int box_w = full ? GRID_COLS : inner + 2;
    int box_h = full ? GRID_ROWS : n + 2;           /* rows including both borders */
    int top = full ? 0 : (GRID_ROWS - (n + 2)) / 2;
    int left = full ? 0 : (GRID_COLS - box_w) / 2;
    if (top < 0) top = 0;
    /* Full screen: the text block is centred inside; rows between stay empty. */
    int text_left = full ? (GRID_COLS - text_max) / 2 : left + 2;
    int text_top = full ? (GRID_ROWS - n) / 2 : top + 1;
    if (full) { inner = GRID_COLS - 2; }

    grid_clear();
    box_char(left, top, "┌");
    box_char(left + 1, top, " ");   /* two spaces so the dump's ▓▓ mark is not the title */
    box_char(left + 2, top, " ");
    for (int c = 3; c < box_w - 1; c++) box_char(left + c, top, "─");
    box_char(left + box_w - 1, top, "┐");
    grid_invert(top, left, left + box_w - 1);
    char tshow[64];
    snprintf(tshow, sizeof tshow, "%s", title);
    if ((int)strlen(tshow) > inner - 2) tshow[inner - 2] = '\0';
    int tlen = (int)strlen(tshow);
    int tcol = left + 3 + (box_w - 4 - tlen) / 2;
    if (tcol < left + 3) tcol = left + 3;
    grid_puts(tcol, top, tshow, 1);
    for (int r = top + 1; r < top + box_h - 1; r++) {
        box_char(left, r, "│");
        box_char(left + box_w - 1, r, "│");
    }
    for (int i = 0; i < n; i++) {
        int r = text_top + i;
        if (!store[i][0]) {
            if (full) for (int c = text_left; c < text_left + text_max; c++) box_char(c, r, "─");
            else for (int c = 1; c < box_w - 1; c++) box_char(left + c, r, "─");
        } else {
            grid_puts(text_left, r, store[i], 0);
        }
    }
    int bot = top + box_h - 1;
    box_char(left, bot, "└");
    for (int c = 1; c < box_w - 1; c++) box_char(left + c, bot, "─");
    box_char(left + box_w - 1, bot, "┘");

    grid_plain_frame();   /* pop-ups are drawn at Default sizes */
    dirty = 0;
    if (present_one)
        for (int i = 0; i < PRESENT_BUFFERS; i++) present_one();
}

void ui_busy(const char *title, const char *detail)      { busy_draw(title, detail, 0); }
void ui_busy_full(const char *title, const char *detail) { busy_draw(title, detail, 1); }

static void engine_name(const system_entry_t *sys, char *out, size_t n) {
    if (!sys) { snprintf(out, n, "unknown"); return; }
    if (sys->target == LAUNCH_RETROARCH) {
        const char *core = sys->core_or_path ? sys->core_or_path : "";
        const char *cut = strstr(core, "_libretro");
        char shortn[40];
        size_t L = cut ? (size_t)(cut - core) : strlen(core);
        if (L >= sizeof shortn) L = sizeof shortn - 1;
        memcpy(shortn, core, L);
        shortn[L] = '\0';
        if (shortn[0]) snprintf(out, n, "RetroArch / %s", shortn);
        else snprintf(out, n, "RetroArch");
    } else if (sys->target == LAUNCH_PPSSPP) snprintf(out, n, "PPSSPP");
    else if (sys->target == LAUNCH_DRASTIC) snprintf(out, n, "Drastic");
    else if (sys->target == LAUNCH_OPENBOR) snprintf(out, n, "OpenBOR");
    else if (sys->target == LAUNCH_PCSX) snprintf(out, n, "PCSX");
    else if (sys->target == LAUNCH_PORTMASTER) snprintf(out, n, "PortMaster");
    else if (sys->target == LAUNCH_SCRIPT) snprintf(out, n, "Script from the card");
    else snprintf(out, n, "Standalone");
}

static const char *card_of(const char *path) {
    if (path && (strstr(path, "/mnt/sdcard") || strstr(path, "/sdcard/") || strstr(path, "TF2")))
        return "TF2";
    return "TF1";
}

static void show_loading(const system_entry_t *sys, const char *path, const char *name, const char *title) {
    char engine[64], detail[512];
    engine_name(sys, engine, sizeof engine);
    const char *tip = (sys && sys->target == LAUNCH_RETROARCH)
        ? "\nTip: press MENU in-game to open the RetroArch menu" : "";
    snprintf(detail, sizeof detail,
             "Game    %.48s\nSystem  %.32s\nEngine  %.48s\nCard    %s\n"
             "\nStarting emulator, please wait...%s",
             name, title, engine, card_of(path), tip);
    ui_busy_full("Loading ROM", detail);
}

void ui_init(void) {
    should_exit = 0; apps_msg[0] = '\0'; back_top = 0; eng_tab = ENG_CPU; sys_index = 0; screen = SCREEN_MAIN;
    theme_load();
    uistyle_load();
    scheme_colors();
    volume_load();
    brightness_load();   /* no saved file: leave the hardware level as stock set it */
    screentimeout_load();
    font_load();
    /* Two cards: nothing to scan yet, Game Room asks which card first (a resume loads its card). */
    if (romscan_card_count() < 2 && !romscan_init_cached()) {   /* cache hit: no wait screen */
        ui_busy("Scanning for ROMs", NULL);
        romscan_init();
    }
    go_replace(SCREEN_MAIN);
    resume_load();   /* valid resume replaces Main; the file is removed either way */
}
void ui_set_eng_tab(eng_tab_t t) { eng_tab = t; dirty = 1; }
screen_t ui_screen(void) { return screen; }
eng_tab_t ui_eng_tab(void) { return eng_tab; }
int ui_list_selected(void) { return selected; }
int ui_list_scroll(void) { return scroll; }
int ui_list_window(void) { return list_window(); }
void ui_show(screen_t s) {
    back_top = 0; screen = s; selected = 0; scroll = 0; dirty = 1;
    if (s == SCREEN_ROMS) sys_index = romscan_index_of("GBA");
}
int ui_dirty(void) { return dirty; }
int ui_should_exit(void) { return should_exit; }

/* Settings > Device (ReduxOS): rows from `reduxos-settings list`; Left/Right pick among its choices, A asks
   the root side to apply. The choices are read only for the selected row. */
static devset_row_t dev_rows[DEVSET_MAX];
static int dev_n;
static char dev_buf[8192];
static const char *dev_choice[DEVSET_CHOICES_MAX];
static int dev_nchoice = -1, dev_choice_row = -1, dev_pick = -1;   /* dev_pick: index into dev_choice, -1 = current */
static char dev_msg[96];
static uint32_t dev_wait_until;     /* polling the status file until then */
static char dev_wait_key[40], dev_old_stamp[40];
static void dev_reload(void) {
    int n = devset_load(dev_rows, DEVSET_MAX);
    dev_n = n < 0 ? 0 : n;
    if (n < 0) snprintf(dev_msg, sizeof dev_msg, "  Device settings are not available on this system.");
    dev_choice_row = -1; dev_pick = -1;
}
static void dev_load_choices(void) {
    if (dev_choice_row == selected || selected >= dev_n) return;
    dev_choice[0] = "";   /* "(default)": KEY= resets */
    int n = devset_choices(dev_rows[selected].key, dev_buf, sizeof dev_buf, dev_choice + 1, DEVSET_CHOICES_MAX - 1);
    dev_nchoice = n < 0 ? 1 : n + 1;
    dev_choice_row = selected; dev_pick = -1;
}
static const char *dev_value_shown(int row) {
    const char *v = (row == dev_choice_row && dev_pick >= 0) ? dev_choice[dev_pick] : dev_rows[row].value;
    return v[0] ? v : "(default)";
}

static int list_count(void) {
    switch (screen) {
    case SCREEN_MAIN:     return COUNT(main_items);
    case SCREEN_SYSTEMS:  return romscan_systems();
    case SCREEN_CARDS:    return 2;
    case SCREEN_ROMS:     return romscan_roms(sys_index);
    case SCREEN_FAVS:     return favorites_count();
    case SCREEN_SETTINGS: return COUNT(settings_items);
    case SCREEN_UI_COLORS: return N_PRESETS;
    case SCREEN_UI:       return UI_ROWS;
    case SCREEN_AUDIO:    return COUNT(audio_items);
    case SCREEN_INTERNET: return COUNT(internet_items);
    case SCREEN_APPS:     return apps_count();
    case SCREEN_WIFI:     return wifi_count();
    case SCREEN_SYSTEM_DEFAULTS: return N_SYSTEM_ROWS;
    case SCREEN_PACKAGES: return pkgs_count();
    case SCREEN_DEVICE:   return dev_n;
    default:              return 0;
    }
}

static void clamp_scroll(void) {
    int n = list_count();
    int window = n < list_window() ? n : list_window();
    if (window < 1) { scroll = 0; return; }
    if (selected < 0) selected = 0;
    if (selected >= n) selected = n - 1;
    if (selected < scroll) scroll = selected;
    if (selected >= scroll + window) scroll = selected - window + 1;
}

/* Left/Right on the Game Room lists: move a whole window. The cursor keeps its row on
   screen, like turning a page. Stops at the ends (no wrap), so it can't overshoot. */
static void page(int dir) {
    int n = list_count();
    if (n < 1) return;
    int window = n < list_window() ? n : list_window();
    int last_top = n - window;
    selected += dir * window;
    scroll += dir * window;
    if (selected < 0) selected = 0;
    if (selected > n - 1) selected = n - 1;
    if (scroll < 0) scroll = 0;
    if (scroll > last_top) scroll = last_top;
    clamp_scroll();
    dirty = 1;
}

/* Just before /tmp/.next: so the next start opens this list instead of Main.
   Four lines: screen, system key, row, scroll. "roms" (key = system) and "apps" (key = "-")
   are restored. The owner 2026-11-13: apps returned to Main instead of the Apps list. */
static void resume_save(void) {
    FILE *f = fopen(UI_RESUME_PATH, "w");
    if (!f) return;
    if (screen == SCREEN_APPS)
        fprintf(f, "apps\n-\n%d\n%d\n", selected, scroll);
    else if (screen == SCREEN_FAVS)
        fprintf(f, "favs\n-\n%d\n%d\n", selected, scroll);
    else
        fprintf(f, "roms\n%s\n%d\n%d\n%d\n", romscan_key(sys_index), selected, scroll, romscan_card());
    fclose(f);
}

/* Packages: come back to the list with the same row highlighted after apt ran in the terminal. */
static int pkg_resume_row;
static void resume_save_pkgs(void) {
    FILE *f = fopen(UI_RESUME_PATH, "w");
    if (!f) return;
    fprintf(f, "pkgs\n-\n%d\n%d\n", pkg_resume_row, scroll);
    fclose(f);
}

static void resume_clear(void) { remove(UI_RESUME_PATH); }

static int resume_load(void) {
    FILE *f = fopen(UI_RESUME_PATH, "r");
    if (!f) return 0;
    char screen_tok[32], key[64], rowb[32], scrb[32], cardb[32] = "-1";
    int got = fgets(screen_tok, sizeof screen_tok, f)
           && fgets(key, sizeof key, f)
           && fgets(rowb, sizeof rowb, f)
           && fgets(scrb, sizeof scrb, f);
    if (got && !fgets(cardb, sizeof cardb, f)) snprintf(cardb, sizeof cardb, "-1");   /* older file */
    fclose(f);
    remove(UI_RESUME_PATH);
    if (!got) return 0;
    screen_tok[strcspn(screen_tok, "\r\n")] = 0;
    key[strcspn(key, "\r\n")] = 0;
    if (strcmp(screen_tok, "apps") == 0) {
        int row = -1, scr = 0;
        apps_rescan();
        if (sscanf(rowb, "%d", &row) != 1 || row < 0 || row >= apps_count()) return 0;
        sscanf(scrb, "%d", &scr);
        push_back(SCREEN_MAIN);   /* B goes back to Main, as when Apps was opened from it */
        screen = SCREEN_APPS;
        selected = row;
        scroll = scr < 0 ? 0 : scr;
        clamp_scroll();
        dirty = 1;
        return 1;
    }
    if (strcmp(screen_tok, "favs") == 0) {
        int row = -1, scr = 0;
        if (sscanf(rowb, "%d", &row) != 1 || row < 0 || row >= favorites_count()) return 0;
        sscanf(scrb, "%d", &scr);
        push_back(SCREEN_MAIN);   /* B goes back to Main: Favorites spans both cards */
        screen = SCREEN_FAVS;
        fav_msg[0] = '\0';
        selected = row;
        scroll = scr < 0 ? 0 : scr;
        clamp_scroll();
        dirty = 1;
        return 1;
    }
    if (strcmp(screen_tok, "pkgs") == 0) {
        int row = -1, scr = 0;
        pkgs_refresh();
        if (sscanf(rowb, "%d", &row) != 1 || row < 0 || row >= pkgs_count()) return 0;
        sscanf(scrb, "%d", &scr);
        /* Same path as Settings > System > Packages, so B walks back through them. */
        push_back(SCREEN_MAIN);
        push_back(SCREEN_SETTINGS);
        push_back(SCREEN_SYSTEM_DEFAULTS);
        screen = SCREEN_PACKAGES;
        stock_msg[0] = '\0';
        selected = row;
        scroll = scr < 0 ? 0 : scr;
        clamp_scroll();
        dirty = 1;
        return 1;
    }
    if (strcmp(screen_tok, "roms") != 0 || !key[0]) return 0;
    int card = -1;
    sscanf(cardb, "%d", &card);
    if (card >= 0 && romscan_card_count() == 2) {
        if (romscan_use_card(card, 0) != 1) {
            ui_busy("Scanning for ROMs", card ? "TF2" : "TF1");
            romscan_use_card(card, 1);
        }
    } else {
        card = -1;
        if (romscan_card() >= 0 || romscan_systems() == 0) romscan_init();
    }
    int sys = -1;
    for (int i = 0; i < romscan_systems(); i++)
        if (strcmp(romscan_key(i), key) == 0) { sys = i; break; }
    int row = -1, scr = 0;
    if (sys < 0 || sscanf(rowb, "%d", &row) != 1) return 0;
    if (row < 0 || row >= romscan_roms(sys)) return 0;
    sscanf(scrb, "%d", &scr);
    /* Same path as Game Room → Systems → ROM list, so B walks back through both. */
    push_back(SCREEN_MAIN);
    if (card >= 0) push_back(SCREEN_CARDS);
    push_back(SCREEN_SYSTEMS);
    screen = SCREEN_ROMS;
    sys_index = sys;
    selected = row;
    scroll = scr < 0 ? 0 : scr;
    clamp_scroll();
    dirty = 1;
    return 1;
}

static void switch_eng_tab(int delta) {
    eng_editing = 0;
    eng_tab = (eng_tab_t)((eng_tab + delta + ENG_TAB_COUNT) % ENG_TAB_COUNT);
    if (eng_tab == ENG_INPUT) memset(in_held, 0, sizeof in_held);   /* nothing is lit on arrival */
    dirty = 1;
}

/* On-screen keyboard. The letter layer is a-z (shift latches), digits, and . - _ .
   "sym" switches to every printable ASCII byte (0x20-0x7E) in order, 16 per row,
   same 90x30 grid and one cell per key. The password is stars on screen and is
   wiped on Back, on connect, and when leaving the keyboard. It is never written
   to a file here. */
static const char *kb_rows[] = {
    "1234567890",
    "qwertyuiop",
    "asdfghjkl",
    "zxcvbnm.-_"
};
#define KB_ALPHA_ROWS 4
static const char *sym_rows[] = {
    " !\"#$%&'()*+,-./",   /* 0x20-0x2F */
    "0123456789:;<=>?",    /* 0x30-0x3F */
    "@ABCDEFGHIJKLMNO",    /* 0x40-0x4F */
    "PQRSTUVWXYZ[\\]^_",   /* 0x50-0x5F */
    "`abcdefghijklmno",    /* 0x60-0x6F */
    "pqrstuvwxyz{|}~"      /* 0x70-0x7E */
};
#define KB_SYM_ROWS 6
_Static_assert(sizeof " !\"#$%&'()*+,-./" == 17, "sym row 0x20");
_Static_assert(sizeof "0123456789:;<=>?" == 17, "sym row 0x30");
_Static_assert(sizeof "@ABCDEFGHIJKLMNO" == 17, "sym row 0x40");
_Static_assert(sizeof "PQRSTUVWXYZ[\\]^_" == 17, "sym row 0x50");
_Static_assert(sizeof "`abcdefghijklmno" == 17, "sym row 0x60");
_Static_assert(sizeof "pqrstuvwxyz{|}~" == 16, "sym row 0x70");
static const char *kb_acts[] = { "space", "del", "shift", "sym", "OK" };
#define KB_ACT_SPACE 0
#define KB_ACT_DEL   1
#define KB_ACT_SHIFT 2
#define KB_ACT_SYM   3
#define KB_ACT_OK    4
#define KB_ACTS 5

static int kb_char_rows(void) { return key_sym ? KB_SYM_ROWS : KB_ALPHA_ROWS; }

static void wipe_pass(void) {
    volatile char *v = wifi_pass;
    for (size_t i = 0; i < sizeof wifi_pass; i++) v[i] = 0;
    wifi_pass_len = 0;
}

static void wipe_retry(void) {
    volatile char *v = wifi_retry;
    for (size_t i = 0; i < sizeof wifi_retry; i++) v[i] = 0;
}

static void wifi_show_result(const char *ssid, int rc) {
    snprintf(wifi_result_ssid, sizeof wifi_result_ssid, "%s", ssid ? ssid : "");
    wifi_result_ok = rc == 0;
    if (rc == 0) wipe_retry();
    if (screen == SCREEN_WIFI_KEY) back();
    if (screen != SCREEN_WIFI_RESULT) go(SCREEN_WIFI_RESULT);
    else dirty = 1;
}

static void wifi_begin(const wifi_ap_t *ap, const char *pw) {
    wipe_retry();
    if (pw && pw[0]) snprintf(wifi_retry, sizeof wifi_retry, "%s", pw);
    ui_busy("Connecting", ap ? ap->ssid : "");
    int rc = ap ? wifi_connect(ap->ssid, (pw && pw[0]) ? pw : NULL) : -1;
    wifi_show_result(ap ? ap->ssid : "", rc);
}

static void wifi_rescan(void) {
    ui_busy("Scanning for Wi-Fi networks", NULL);
    wifi_msg[0] = '\0';
    if (wifi_scan() < 0) snprintf(wifi_msg, sizeof wifi_msg, "scan failed");
    else if (wifi_count() == 0) snprintf(wifi_msg, sizeof wifi_msg, "no networks");
    selected = 0;
    scroll = 0;
    dirty = 1;
}

static void wifi_type(char ch) {
    if (wifi_pass_len + 1 < (int)sizeof wifi_pass) {
        wifi_pass[wifi_pass_len++] = ch;
        wifi_pass[wifi_pass_len] = '\0';
    }
    dirty = 1;
}

static void wifi_submit(void) {
    const wifi_ap_t *ap = wifi_ap(wifi_pick);
    const char *pw = wifi_pass_len ? wifi_pass : NULL;
    wifi_begin(ap, pw);
    wipe_pass();
}

static int kb_cols(int row) {
    if (row >= 0 && row < kb_char_rows())
        return (int)strlen(key_sym ? sym_rows[row] : kb_rows[row]);
    if (row == kb_char_rows()) return KB_ACTS;
    return 0;
}

static void wifi_key_button(logical_button_t btn) {
    int cols = kb_cols(key_row);
    if (btn == LB_LEFT && cols)  { key_col = (key_col - 1 + cols) % cols; dirty = 1; }
    if (btn == LB_RIGHT && cols) { key_col = (key_col + 1) % cols; dirty = 1; }
    if (btn == LB_UP || btn == LB_DOWN) {
        int rows = kb_char_rows() + 1;
        key_row = (key_row + (btn == LB_UP ? rows - 1 : 1)) % rows;
        cols = kb_cols(key_row);
        if (cols > 0 && key_col >= cols) key_col = cols - 1;
        dirty = 1;
    }
    if (btn == LB_B) { wipe_pass(); back(); return; }
    if (btn == LB_START) { wifi_submit(); return; }
    if (btn != LB_A) return;
    if (key_row < kb_char_rows()) {
        char ch = (key_sym ? sym_rows[key_row] : kb_rows[key_row])[key_col];
        if (!key_sym && key_shift && ch >= 'a' && ch <= 'z') ch = (char)(ch - 'a' + 'A');
        wifi_type(ch);
        return;
    }
    if (key_col == KB_ACT_SPACE) wifi_type(' ');
    else if (key_col == KB_ACT_DEL) {
        if (wifi_pass_len > 0) {
            wifi_pass_len--;
            wifi_pass[wifi_pass_len] = '\0';
            dirty = 1;
        }
    } else if (key_col == KB_ACT_SHIFT) { key_shift = !key_shift; dirty = 1; }
    else if (key_col == KB_ACT_SYM) {
        key_sym = !key_sym;
        key_row = kb_char_rows();
        key_col = KB_ACT_SYM;
        dirty = 1;
    } else wifi_submit();
}

static void wifi_open_key(void) {
    wifi_pick = selected;
    key_row = 0;
    key_col = 0;
    key_shift = 0;
    key_sym = 0;
    wipe_pass();
    go(SCREEN_WIFI_KEY);
}

/* App Center launch (menu option A: Music/Video/Documents/File Manager open the
   stock app directly from Main; Apps lists the rest, sorted by name). */
static void app_start(int app) {
    apps_msg[0] = '\0';
    if (!apps_launchable(app)) { snprintf(apps_msg, sizeof apps_msg, "Not available yet"); dirty = 1; return; }
    volume_apply();
    if (screen == SCREEN_APPS) resume_save();   /* come back to this row, not Main */
    int rc = apps_launch(app);
    if (rc != 0 && screen == SCREEN_APPS) resume_clear();
    if (rc == 0) {
        char detail[160];
        snprintf(detail, sizeof detail, "App     %s\n\nStarting, please wait...", apps_name(app));
        ui_busy_full("Loading App", detail);
        should_exit = 1;
    } else if (rc == APPS_INSTALL_REQUESTED) {
        /* Optional package (ReduxOS): the root side installs it; the row shows progress on rescan. */
        snprintf(apps_msg, sizeof apps_msg, "Install requested: %.40s", apps_name(app));
        apps_rescan();
        dirty = 1;
    } else {
        snprintf(apps_msg, sizeof apps_msg, "%s",
                 rc == -2 ? "Not installed on this device"
                 : rc == APPS_INSTALL_BUSY ? "Already installing, please wait"
                 : rc == APPS_INSTALL_DONE ? "Already installed"
                 : "Could not start");
        dirty = 1;
    }
}

/* ---- Engineering CPU controls (F5 step 3). Values only from the chip's lists; the platform layer
   validates again, writes, reads back and logs. Nothing here is kept after a restart unless saved. ---- */
static int opp_index(const eng_cpu_t *c, int mhz) {
    for (int i = 0; i < c->n_opps; i++) if (c->opps_mhz[i] == mhz) return i;
    return 0;
}

static void eng_result(int rc, const char *what) {
    if (rc == 0)       snprintf(eng_msg, sizeof eng_msg, "Applied: %.40s. Lost at restart unless saved (X).", what);
    else if (rc == -1) snprintf(eng_msg, sizeof eng_msg, "Refused: %.40s is not in the chip's list.", what);
    else               snprintf(eng_msg, sizeof eng_msg, "Failed: %.40s did not read back. See eng-writes.log.", what);
}

static void eng_cpu_button(logical_button_t btn) {
    eng_cpu_t c;
    platform_cpu_info(&c);
    if (!eng_editing) {
        if (btn == LB_UP)   eng_row = (eng_row + ENG_ROW_COUNT - 1) % ENG_ROW_COUNT;
        if (btn == LB_DOWN) eng_row = (eng_row + 1) % ENG_ROW_COUNT;
        if (btn == LB_A) {
            if (eng_row >= ENG_ROW_CPU1) {
                int cpu = eng_row - ENG_ROW_CPU1 + 1, on = !platform_cpu_online(cpu);
                char what[32];
                snprintf(what, sizeof what, "cpu%d %s", cpu, on ? "online" : "offline");
                eng_result(platform_eng_set_core(cpu, on), what);
            } else if (eng_row == ENG_ROW_GOV) {
                eng_pick = 0;
                for (int i = 0; i < c.n_govs; i++) if (strcmp(c.govs[i], c.governor) == 0) eng_pick = i;
                eng_editing = c.n_govs > 0;
            } else {
                eng_pick = opp_index(&c, eng_row == ENG_ROW_MIN ? c.min_mhz : c.max_mhz);
                eng_editing = c.n_opps > 0;
            }
        }
        dirty = 1;
        return;
    }
    if (btn == LB_B) { eng_editing = 0; dirty = 1; return; }
    if (btn == LB_LEFT || btn == LB_RIGHT) {
        int d = btn == LB_RIGHT ? 1 : -1;
        if (eng_row == ENG_ROW_GOV) {
            eng_pick = (eng_pick + d + c.n_govs) % c.n_govs;
        } else {
            int next = eng_pick + d;
            /* min never above the current max, max never below the current min */
            if (next >= 0 && next < c.n_opps &&
                (eng_row == ENG_ROW_MIN ? c.opps_mhz[next] <= c.max_mhz : c.opps_mhz[next] >= c.min_mhz))
                eng_pick = next;
        }
    }
    if (btn == LB_A) {
        char what[48];
        int rc;
        if (eng_row == ENG_ROW_GOV) {
            snprintf(what, sizeof what, "governor %s", c.govs[eng_pick]);
            rc = platform_eng_set_governor(c.govs[eng_pick]);
        } else {
            int v = c.opps_mhz[eng_pick];
            int mn = eng_row == ENG_ROW_MIN ? v : c.min_mhz, mx = eng_row == ENG_ROW_MAX ? v : c.max_mhz;
            snprintf(what, sizeof what, "%s %d MHz", eng_row == ENG_ROW_MIN ? "min" : "max", v);
            rc = platform_eng_set_freq_mhz(mn, mx);
        }
        eng_result(rc, what);
        eng_editing = 0;
    }
    dirty = 1;
}

/* Start one game: the ROM list and Favorites share this. key = system folder key, own_core =
   the entry's own core (Ports) or NULL, is_script = a .sh from the card's Roms/PORTS. */
static void launch_rom(const char *key, const char *path, const char *own_core, int is_script,
                       const char *name) {
    const system_entry_t *sys = systems_lookup(key);
    system_entry_t port_sys;
    if (sys && sys->target == LAUNCH_REDUX_RUN) {
        /* ReduxOS: redux-run picks the runner for games, ports and apps alike. */
    } else if (sys && own_core) {   /* Ports: the entry's own core */
        port_sys = *sys;
        port_sys.core_or_path = own_core;
        sys = &port_sys;
    } else if (sys && is_script) {
        /* A .sh from the card's Roms/PORTS: always listed and run (the owner A, 2026-11-16). */
        port_sys = *sys;
        port_sys.target = LAUNCH_SCRIPT;
        port_sys.core_or_path = path;
        sys = &port_sys;
    }
    if (!sys || !path || !path[0]) return;
    int idx = romscan_index_of(key);
    const char *title = (idx >= 0 && strcmp(romscan_key(idx), key) == 0) ? romscan_title(idx) : key;
    resume_save();
    volume_apply();
    if (launcher_start(sys->target, sys->core_or_path,
                       sys->target == LAUNCH_SCRIPT ? NULL : path) == 0) {
        show_loading(sys, path, name, title);
        should_exit = 1;
    } else
        resume_clear();
}

void ui_button(logical_button_t btn, int pressed, uint32_t now_ms) {
    /* Input tab: every button is shown; only L1/R1 (tab), B (exit) and M (Main) keep their jobs. */
    /* A release always clears its light: R1, B and M leave the tab before they are let go. */
    if (!pressed && btn > LB_NONE && btn < LB_COUNT) in_held[btn] = 0;
    if (screen == SCREEN_ENG && eng_tab == ENG_INPUT) {
        input_record(btn, pressed, now_ms);
        dirty = 1;
        if (btn != LB_L1 && btn != LB_R1 && btn != LB_B && btn != LB_MENU) return;
    }
    if (os_hotkeys) {
        if (btn == LB_MENU) {
            menu_down = pressed;
            if (pressed) { menu_tap = 1; return; }
            if (!menu_tap) return;                 /* M was a modifier: no Main */
            menu_tap = 0;
            pressed = 1;                           /* a plain tap: act now, as a press */
        } else if (pressed) {
            menu_tap = 0;                          /* another button while M is held */
        }
        if (btn == LB_VOL_UP || btn == LB_VOL_DOWN) {
            if (pressed && menu_down)              /* M+Vol = brightness, done by the OS */
                reread_until = (now_ms ? now_ms : 1) + 1500;
            else if (pressed)                      /* Vol: the OS steps it; we only show it */
                vol_until = (now_ms ? now_ms : 1) + 1500;
            dirty = 1;
            return;
        }
    }
    if ((btn == LB_VOL_UP || btn == LB_VOL_DOWN) && pressed) {
        volume_step(btn == LB_VOL_UP ? +1 : -1);
        vol_until = (now_ms ? now_ms : 1) + 1500;
        dirty = 1;
        return;
    }
    if (screen == SCREEN_ENG_CONFIRM && btn == LB_A) {
        if (pressed) { a_down_at = now_ms ? now_ms : 1; hold_ms = 0; }
        else { a_down_at = 0; hold_ms = 0; }          /* released early: cancel */
        dirty = 1;
        return;
    }
    /* One A tap must never run a destructive action. The clock starts at the
       first press; a repeat press does not move it. Release, or any other
       button, leaves the screen without running it. */
    if (screen == SCREEN_STOCK_CONFIRM || screen == SCREEN_RESTART_CONFIRM
        || screen == SCREEN_POWEROFF_CONFIRM
        || screen == SCREEN_BOOT_CONFIRM || screen == SCREEN_RESET_CONFIRM
        || screen == SCREEN_UPDATE_CONFIRM || screen == SCREEN_PKG_CONFIRM) {
        if (btn == LB_A) {
            if (pressed) {
                if (!a_down_at && !stock_started)
                    a_down_at = now_ms ? now_ms : 1;
            } else if (a_down_at && !stock_started) {
                a_down_at = 0;   /* released before 3 s: stay, reset the bar */
                hold_ms = 0;
            }
        } else if (pressed) {
            a_down_at = 0;
            hold_ms = 0;
            back();
        }
        dirty = 1;
        return;
    }
    if (!pressed) return;

    /* M (Menu) goes straight to the Main menu from anywhere. Confirm screens never get here:
       there, M cancels like any other button. */
    if (btn == LB_MENU) { ui_show(SCREEN_MAIN); return; }

    /* Shoulders are not Wi-Fi navigation. L2/R2 are not logical buttons, so they never get here. */
    if ((screen == SCREEN_WIFI || screen == SCREEN_WIFI_KEY) &&
        (btn == LB_L1 || btn == LB_R1))
        return;

    if (screen == SCREEN_WIFI_KEY) { wifi_key_button(btn); return; }

    /* While a CPU value is being edited, Left/Right/A/B belong to the editor. */
    if (screen == SCREEN_ENG && eng_tab == ENG_CPU &&
        (eng_editing ? (btn == LB_LEFT || btn == LB_RIGHT || btn == LB_A || btn == LB_B
                        || btn == LB_UP || btn == LB_DOWN || btn == LB_L1 || btn == LB_R1)
                     : (btn == LB_UP || btn == LB_DOWN || btn == LB_A))) {
        if (!(eng_editing && (btn == LB_UP || btn == LB_DOWN || btn == LB_L1 || btn == LB_R1)))
            eng_cpu_button(btn);
        return;
    }
    /* Logs: Left/Right pick the log. Tabs change only with L1/R1, never A (the owner, 2026-11-17). */
    if (screen == SCREEN_ENG && eng_tab == ENG_LOGS && (btn == LB_LEFT || btn == LB_RIGHT)) {
        eng_log_src = (eng_log_src + (btn == LB_RIGHT ? 1 : 2)) % 3;
        dirty = 1;
        return;
    }
    if (screen == SCREEN_ENG && eng_tab == ENG_DISPLAY && btn == LB_A) {
        ui_busy("LED and rumble test", "Red LED 1 s, green LED off 1 s, rumble 0.5 s.\nThe green LED always comes back on.");
        snprintf(eng_msg, sizeof eng_msg, "%s", platform_led_rumble_test() == 0
                 ? "LED and rumble test done. Logged." : "LED/rumble test: a write failed. See eng-writes.log.");
        dirty = 1;
        return;
    }
    if (screen == SCREEN_ENG && eng_tab == ENG_UPDATE && (btn == LB_UP || btn == LB_DOWN)) {
        buildhist_entry_t h[BUILDHIST_MAX];
        int rows = 1 + platform_build_history(h, BUILDHIST_MAX);
        upd_row = (upd_row + (btn == LB_DOWN ? 1 : rows - 1)) % rows;
        dirty = 1;
        return;
    }
    if (screen == SCREEN_ENG && eng_tab == ENG_UPDATE && btn == LB_A && upd_row > 0) {
        /* Roll back (step 3): only to a build that reached the menu and is still kept here. */
        buildhist_entry_t h[BUILDHIST_MAX];
        int n = platform_build_history(h, BUILDHIST_MAX);
        if (upd_row > n) { upd_row = 0; dirty = 1; return; }
        const buildhist_entry_t *e = &h[upd_row - 1];
        if (!strcmp(e->sha, REDUX_BUILD))     snprintf(eng_msg, sizeof eng_msg, "That is the running build.");
        else if (!e->menu)                    snprintf(eng_msg, sizeof eng_msg, "%s never reached the menu: no roll-back to it.", e->sha);
        else if (!platform_update_have(e->sha)) snprintf(eng_msg, sizeof eng_msg, "%s is no longer kept on the device.", e->sha);
        else {
            snprintf(upd_sha, sizeof upd_sha, "%s", e->sha);
            upd_rollback = 1;
            stock_started = 0; stock_msg[0] = '\0';
            go(SCREEN_UPDATE_CONFIRM);
            return;
        }
        dirty = 1;
        return;
    }
    if (screen == SCREEN_ENG && eng_tab == ENG_UPDATE && btn == LB_A) {
        ui_busy("Checking for an update", "Newest dev build from the repo over HTTPS,\nthen a checksum check. Needs Wi-Fi.");
        int rc = platform_update_download(REDUX_BUILD, upd_sha, sizeof upd_sha);
        static const char *why[] = { "Downloaded and checked.", "Already running the newest dev build.",
                                     "Download failed. Is Wi-Fi connected?",
                                     "Checksum mismatch: nothing kept, nothing installed.",
                                     "The release data looks wrong: nothing kept." };
        int i = rc == 0 ? 0 : rc == 1 ? 1 : rc == -1 ? 2 : rc == -2 ? 3 : 4;
        snprintf(eng_msg, sizeof eng_msg, "%s", why[i]);
        if (rc == 0) { upd_rollback = 0; stock_started = 0; stock_msg[0] = '\0'; go(SCREEN_UPDATE_CONFIRM); }
        else dirty = 1;
        return;
    }
    if (screen == SCREEN_ENG && eng_tab == ENG_STORAGE && btn == LB_A) {
        eng_mount_t m[ENG_MAX_MOUNTS];
        platform_mounts(m);
        ui_busy("Checking filesystems", "fsck -n: read-only, never repairs.\nThis can take a minute on a large card.");
        remove("/tmp/redux-fsck.txt");   /* the log of this check only (RAM) */
        for (int k = 0; k < ENG_MAX_MOUNTS; k++)
            fsck_rc[k] = m[k].found ? platform_fsck(m[k].dev) : -1;
        fsck_done = 1;
        dirty = 1;
        return;
    }
    if (screen == SCREEN_ENG && btn == LB_L1) { switch_eng_tab(-1); return; }
    if (screen == SCREEN_ENG && btn == LB_R1) { switch_eng_tab(+1); return; }
    if (screen == SCREEN_ENG && btn == LB_X) {
        snprintf(eng_msg, sizeof eng_msg, "%s", platform_eng_profile_save() == 0
                 ? "Profile saved: applied at every start." : "Saving the profile failed.");
        dirty = 1;
        return;
    }
    if (screen == SCREEN_ENG && btn == LB_Y) {
        snprintf(eng_msg, sizeof eng_msg, "%s", platform_eng_profile_clear() == 0
                 ? "Profile removed: stock settings from the next start." : "Removing the profile failed.");
        dirty = 1;
        return;
    }

    if (screen == SCREEN_WIFI && btn == LB_Y) { wifi_rescan(); return; }

    if (screen == SCREEN_DEVICE && (btn == LB_LEFT || btn == LB_RIGHT) && selected < dev_n) {
        dev_load_choices();
        if (dev_pick < 0) {   /* start from the current value */
            dev_pick = 0;
            for (int i = 0; i < dev_nchoice; i++)
                if (strcmp(dev_choice[i], dev_rows[selected].value) == 0) { dev_pick = i; break; }
        }
        dev_pick = (dev_pick + (btn == LB_RIGHT ? 1 : -1) + dev_nchoice) % dev_nchoice;
        snprintf(dev_msg, sizeof dev_msg, "  A: apply.");
        dirty = 1;
        return;
    }
    if (screen == SCREEN_DEVICE && btn == LB_A && selected < dev_n) {
        if (dev_choice_row != selected || dev_pick < 0) { snprintf(dev_msg, sizeof dev_msg, "  Left/Right: pick a value first."); dirty = 1; return; }
        const char *key = dev_rows[selected].key;
        dev_old_stamp[0] = '\0';
        devset_status(key, dev_old_stamp, sizeof dev_old_stamp);
        if (devset_request(key, dev_choice[dev_pick]) == 0) {
            snprintf(dev_wait_key, sizeof dev_wait_key, "%s", key);
            dev_wait_until = (now_ms ? now_ms : 1) + 5000;
            snprintf(dev_msg, sizeof dev_msg, "  Applying %s...", devset_label(key));
        } else
            snprintf(dev_msg, sizeof dev_msg, "  Could not send the request; nothing changed.");
        dirty = 1;
        return;
    }
    if (screen == SCREEN_UI && (btn == LB_LEFT || btn == LB_RIGHT)) {
        int dir = btn == LB_RIGHT ? +1 : -1;
        if (selected == UI_ROW_BRIGHT)       brightness_step(dir);
        else if (selected == UI_ROW_TIMEOUT) screentimeout_step(dir);
        else if (selected == UI_ROW_FONT)    font_step(dir);   /* the whole screen redraws in it */
        else if (selected == UI_ROW_ACCENT) {
            scheme_index = SCHEME_CUSTOM;
            theme_apply((theme_index + dir + N_PRESETS) % N_PRESETS);
            theme_save();
        } else if (selected >= UI_ROW_STYLE0 && selected <= UI_ROW_STYLE9) {
            if (ui_row_item[selected] >= UIS_TEXT && scheme_index != SCHEME_CUSTOM) {   /* a colour row */
                scheme_index = SCHEME_CUSTOM;
                theme_save();
            }
            uistyle_step(ui_row_item[selected], dir);
        } else if (selected == UI_ROW_SCHEME) {
            scheme_index = (scheme_index + dir + N_SCHEMES) % N_SCHEMES;
            theme_save();
        }
        scheme_colors();
        ui_msg[0] = '\0';
        clamp_scroll();
        dirty = 1;
        return;
    }
    if (screen == SCREEN_UI && btn == LB_A) {
        if (selected == UI_ROW_ACCENT) go(SCREEN_UI_COLORS);
        else if (selected == UI_ROW_RESET) {
            uistyle_reset_fonts();
            snprintf(ui_msg, sizeof ui_msg, "  Header, footer and window sizes are back to Default.");
            dirty = 1;
        }
        return;
    }

    if ((screen == SCREEN_ROMS || screen == SCREEN_SYSTEMS || screen == SCREEN_FAVS)
        && (btn == LB_LEFT || btn == LB_RIGHT)) {
        page(btn == LB_RIGHT ? +1 : -1);
        return;
    }

    /* Setup Utility main menu: Left/Right move between the two columns, keeping the row. */
    if (screen == SCREEN_MAIN && grid_skin() == GRID_SKIN_SETUP && (btn == LB_LEFT || btn == LB_RIGHT)) {
        int to = selected + (btn == LB_RIGHT ? MAIN_LEFT_ROWS : -MAIN_LEFT_ROWS);
        if (to >= 0 && to < COUNT(main_items)) { selected = to; dirty = 1; }
        return;
    }

    int n = list_count();
    if (n && (btn == LB_UP || btn == LB_DOWN)) {
        int dir = btn == LB_DOWN ? 1 : -1;
        int next = selected;
        for (int i = 0; i < n; i++) {
            next = (next + dir + n) % n;
            if (screen != SCREEN_SYSTEM_DEFAULTS || system_selectable(next)) break;
        }
        selected = next;
        if (screen == SCREEN_UI) ui_msg[0] = '\0';
        clamp_scroll();
        dirty = 1;
    }

    if (btn == LB_A && screen == SCREEN_MAIN) {
        if (selected == MAIN_GAME_ROOM) {
            if (romscan_card_count() == 2) go(SCREEN_CARDS);   /* like stock: pick the card */
            else {
                if (romscan_card() >= 0 || romscan_systems() == 0) {   /* a card went away */
                    ui_busy("Scanning for ROMs", NULL);
                    romscan_init();
                }
                go(SCREEN_SYSTEMS);
            }
        }
        if (selected == MAIN_INTERNET)    go(SCREEN_INTERNET);
        if (selected == MAIN_SETTINGS)    { apps_msg[0] = '\0'; go(SCREEN_SETTINGS); }
        if (selected == MAIN_ENGINEERING) go(SCREEN_ENG_CONFIRM);
        if (selected == MAIN_NETWORK)     { go(SCREEN_WIFI); wifi_rescan(); }
        if (selected == MAIN_APPS)        { apps_msg[0] = '\0'; apps_rescan(); go(SCREEN_APPS); }
        if (selected == MAIN_MUSIC)       app_start(APP_MUSIC);
        if (selected == MAIN_VIDEO)       app_start(APP_VIDEO);
        if (selected == MAIN_DOCUMENTS)   app_start(APP_EBOOK_TF1);
        if (selected == MAIN_FILES)       app_start(APP_FILES);
        if (selected == MAIN_RESTART || selected == MAIN_POWEROFF) {
            stock_msg[0] = '\0';
            stock_started = 0;
            go(selected == MAIN_RESTART ? SCREEN_RESTART_CONFIRM : SCREEN_POWEROFF_CONFIRM);
        }
        return;
    }
    if (screen == SCREEN_PACKAGES && (btn == LB_A || btn == LB_X) && pkgs_count() > 0) {
        int inst = pkgs_installed(selected);
        if ((btn == LB_A && !inst) || (btn == LB_X && inst)) {
            pkg_index = selected;
            pkg_remove = inst;
            stock_msg[0] = '\0';
            stock_started = 0;
            go(SCREEN_PKG_CONFIRM);
        }
        return;
    }
    if (btn == LB_A && screen == SCREEN_AUDIO) {
        app_start(audio_app[selected]);
        return;
    }
    if (btn == LB_Y && screen == SCREEN_APPS) {   /* read the cards' APPS folders and packages again */
        apps_msg[0] = '\0';
        apps_rescan();
        if (selected >= apps_count()) selected = apps_count() > 0 ? apps_count() - 1 : 0;
        clamp_scroll();
        dirty = 1;
        return;
    }
    if (btn == LB_A && screen == SCREEN_APPS) {
        app_start(apps_list_id(selected));
        return;
    }
    if (btn == LB_A && screen == SCREEN_SETTINGS) {
        if (selected == SETTINGS_SSH || selected == SETTINGS_SMB) {
            int which = selected == SETTINGS_SSH ? NETSVC_SSH : NETSVC_SMB;
            int on = !netsvc_get(which);
            int rc = netsvc_set(which, on);
            snprintf(apps_msg, sizeof apps_msg, "  %s %s%s", netsvc_name(which), on ? "on" : "off",
                     rc == 0 ? (on ? ": reachable from your network (root login)." : ".")
                     : rc == -1 ? ": could not save the setting; nothing changed."
                                : ": saved, but the service did not switch. Restart to apply.");
            dirty = 1;
            return;
        }
        if (selected == SETTINGS_BT_RADIO) {
            int on = !btchip_enabled();
            int rc = btchip_set(on);
            snprintf(apps_msg, sizeof apps_msg, "  Bluetooth radio %s%s", on ? "on" : "off",
                     rc == 0 ? (on ? ": starting the chip (a few seconds)." : ": off until switched on again.")
                     : rc == -1 ? ": could not save the setting; nothing changed."
                                : ": saved, but the command failed. Restart to apply.");
            dirty = 1;
            return;
        }
        if (selected == SETTINGS_OSK) {
            int on = !oskd_enabled();
            int rc = oskd_set(on);
            snprintf(apps_msg, sizeof apps_msg, "  On-screen keyboard %s%s", on ? "on" : "off",
                     rc == 0 ? (on ? ": Menu + Select over an app." : ".")
                     : rc == -1 ? ": could not save the setting; nothing changed."
                                : ": saved, but it did not start or stop. Restart to apply.");
            dirty = 1;
            return;
        }
        if (selected == SETTINGS_AUDIO)   { apps_msg[0] = '\0'; go(SCREEN_AUDIO); }
        if (selected == SETTINGS_DEVICE && selected < (int)COUNT(settings_items)) {
            dev_msg[0] = '\0'; dev_wait_until = 0; dev_reload(); go(SCREEN_DEVICE);
        }
        if (selected == SETTINGS_SYSTEM)  go(SCREEN_SYSTEM_DEFAULTS);
        if (selected >= 0 && selected < COUNT(settings_app) && settings_app[selected] >= 0)
            app_start(settings_app[selected]);
        if (selected == SETTINGS_UI)      { ui_msg[0] = '\0'; go(SCREEN_UI); }
        return;
    }
    if (btn == LB_A && screen == SCREEN_UI_COLORS) {
        scheme_index = SCHEME_CUSTOM;   /* picking an accent from the list: Custom */
        theme_apply(selected);
        scheme_colors();
        theme_save();
        dirty = 1;
        return;
    }
    /* Favorites (#185 item 19): X in the card picker or the system list opens the list,
       X on a game adds or removes it, X in Favorites removes the highlighted game. */
    if (btn == LB_X && (screen == SCREEN_CARDS || screen == SCREEN_SYSTEMS)) {
        fav_msg[0] = '\0';
        go(SCREEN_FAVS);
        return;
    }
    if (btn == LB_X && screen == SCREEN_ROMS && romscan_roms(sys_index) > 0) {
        int rc = favorites_toggle(romscan_key(sys_index), romscan_rom_path(sys_index, selected),
                                  romscan_rom_core(sys_index, selected),
                                  romscan_rom_is_script(sys_index, selected));
        snprintf(fav_msg, sizeof fav_msg, "  %.40s %s", romscan_rom_name(sys_index, selected),
                 rc == 1 ? "added to Favorites." : rc == 0 ? "removed from Favorites."
                 : rc == -2 ? "not added: Favorites is full." : "not changed: could not save.");
        dirty = 1;
        return;
    }
    if (btn == LB_X && screen == SCREEN_FAVS && favorites_count() > 0) {
        char name[48];
        snprintf(name, sizeof name, "%.40s", favorites_name(selected));
        int rc = favorites_remove(selected);
        snprintf(fav_msg, sizeof fav_msg, "  %s %s", name,
                 rc == 0 ? "removed from Favorites." : "not changed: could not save.");
        clamp_scroll();
        dirty = 1;
        return;
    }
    if (btn == LB_A && screen == SCREEN_FAVS && favorites_count() > 0) {
        const char *path = favorites_path(selected);
        struct stat st;
        if (stat(path, &st) != 0) {
            snprintf(fav_msg, sizeof fav_msg, "  Not found: is its card in? (%s)", card_of(path));
            dirty = 1;
            return;
        }
        launch_rom(favorites_key(selected), path, favorites_core(selected),
                   favorites_is_script(selected), favorites_name(selected));
        return;
    }
    if (btn == LB_A && screen == SCREEN_CARDS) {
        if (romscan_use_card(selected, 0) != 1) {   /* cache miss: scan this card only */
            ui_busy("Scanning for ROMs", selected ? "TF2" : "TF1");
            romscan_use_card(selected, 1);
        }
        go(SCREEN_SYSTEMS);
        return;
    }
    if (btn == LB_A && screen == SCREEN_SYSTEMS) {
        if (romscan_systems() > 0) { sys_index = selected; fav_msg[0] = '\0'; go(SCREEN_ROMS); }
        return;
    }
    if (btn == LB_A && screen == SCREEN_ROMS) {
        launch_rom(romscan_key(sys_index), romscan_rom_path(sys_index, selected),
                   romscan_rom_core(sys_index, selected), romscan_rom_is_script(sys_index, selected),
                   romscan_rom_name(sys_index, selected));
        return;
    }
    if (btn == LB_A && screen == SCREEN_SYSTEM_DEFAULTS) {
        if (!system_selectable(selected)) return;
        int action = system_rows[selected].action;
        if (action == SYSTEM_TOOLS) { go(SCREEN_SYSINFO); return; }
        if (action == SYSTEM_BOOT) {
            stock_msg[0] = '\0';
            stock_started = 0;
            go(SCREEN_BOOT_CONFIRM);
            return;
        }
        if (action == SYSTEM_PACKAGES) {
            stock_msg[0] = '\0';
            pkgs_refresh();
            go(SCREEN_PACKAGES);
            return;
        }
        if (action == SYSTEM_RESET) {
            stock_msg[0] = '\0';
            stock_started = 0;
            go(SCREEN_RESET_CONFIRM);
            return;
        }
        if (action == SYSTEM_RESTART || action == SYSTEM_POWEROFF || action == SYSTEM_STOCK) {
            stock_msg[0] = '\0';
            stock_started = 0;
            go(action == SYSTEM_RESTART ? SCREEN_RESTART_CONFIRM
               : action == SYSTEM_POWEROFF ? SCREEN_POWEROFF_CONFIRM
               : SCREEN_STOCK_CONFIRM);
            return;
        }
        return;
    }
    if (btn == LB_A && screen == SCREEN_WIFI) {
        const wifi_ap_t *ap = wifi_ap(selected);
        if (!ap) return;
        if (ap->open) wifi_begin(ap, NULL);
        else wifi_open_key();
        return;
    }
    if (screen == SCREEN_WIFI_RESULT && btn == LB_A && !wifi_result_ok) {
        char ssid[WIFI_SSID_MAX];
        snprintf(ssid, sizeof ssid, "%s", wifi_result_ssid);
        ui_busy("Connecting", ssid);
        int rc = wifi_connect(ssid, wifi_retry[0] ? wifi_retry : NULL);
        wifi_show_result(ssid, rc);
        return;
    }
    if (btn == LB_B && screen == SCREEN_WIFI_RESULT) wipe_retry();
    if (btn == LB_B && screen != SCREEN_MAIN) back();
}

void ui_tick(uint32_t now_ms) {
    if (vol_until && now_ms >= vol_until) { vol_until = 0; dirty = 1; }
    if (dev_wait_until) {
        char st[40] = "";
        int r = devset_status(dev_wait_key, st, sizeof st);
        if (r >= 0 && strcmp(st, dev_old_stamp) != 0) {
            snprintf(dev_msg, sizeof dev_msg, "  %s: %s", devset_label(dev_wait_key), r ? "applied." : "refused.");
            dev_wait_until = 0;
            int keep = selected;
            dev_reload(); selected = keep < dev_n ? keep : 0;
            dirty = 1;
        } else if (now_ms >= dev_wait_until) {
            snprintf(dev_msg, sizeof dev_msg, "  %s: no answer yet. Check again later.", devset_label(dev_wait_key));
            dev_wait_until = 0;
            dirty = 1;
        }
    }
    if (reread_until) {
        int before = brightness_get();
        brightness_reread();
        if (brightness_get() != before) dirty = 1;
        if (now_ms >= reread_until) reread_until = 0;
    }
    if (screen == SCREEN_ENG_CONFIRM && a_down_at) {
        hold_ms = now_ms - a_down_at;
        if (hold_ms >= HOLD_TO_ENTER_MS) { eng_msg[0] = '\0'; eng_row = 0; eng_editing = 0; go_replace(SCREEN_ENG); }   /* B from Engineering -> Main */
        dirty = 1;
    }
    if ((screen == SCREEN_STOCK_CONFIRM || screen == SCREEN_RESTART_CONFIRM
         || screen == SCREEN_POWEROFF_CONFIRM
         || screen == SCREEN_BOOT_CONFIRM || screen == SCREEN_RESET_CONFIRM || screen == SCREEN_UPDATE_CONFIRM
         || screen == SCREEN_PKG_CONFIRM)
        && a_down_at && !stock_started) {
        hold_ms = now_ms - a_down_at;
        if (hold_ms >= HOLD_DESTRUCT_MS) {
            a_down_at = 0;
            if (screen == SCREEN_BOOT_CONFIRM) {
                /* One action per visit: stock_started blocks a second run until B. */
                int to_stock = bootscreen_is_redux();
                ui_busy("Boot Screen", to_stock ? "Restoring the stock boot screen..."
                                                : "Installing the Redux boot screen...");
                int rc = to_stock ? bootscreen_restore() : bootscreen_install();
                stock_started = 1;
                snprintf(stock_msg, sizeof stock_msg, "%s", bootscreen_message(rc));
            } else if (screen == SCREEN_UPDATE_CONFIRM) {
                ui_busy("Installing", "Copying the new build, then reboot.");
                int rc = platform_update_install(upd_sha, REDUX_BUILD, upd_rollback ? "rollback" : "update");
                stock_started = 1;
                if (rc == 0) {
                    /* Boot logo follows the build (the owner 2026-11-17 A; 13:44: it comes with dmenu.bin) unless the
                       user put the stock logo back. Same checked in-place write as Boot Screen; a failure
                       leaves the old logo (bootscreen writes the old bytes back) and still reboots. */
                    if (platform_update_logo_changed() && !bootscreen_chose_stock()) {
                        ui_busy("Installing", "Writing this build's boot logo.");
                        int b = bootscreen_install();
                        if (b != BOOTSCREEN_OK)
                            fprintf(stderr, "[update] boot logo not written: %s\n", bootscreen_message(b));
                    }
                    snprintf(stock_msg, sizeof stock_msg, "Installed %s: rebooting", upd_sha);
                    if (power_reboot() != 0) snprintf(stock_msg, sizeof stock_msg, "Installed %s. Restart to use it.", upd_sha);
                } else {
                    snprintf(stock_msg, sizeof stock_msg, "Install failed: the running build stays.");
                }
            } else if (screen == SCREEN_PKG_CONFIRM) {
                /* apt runs in Redux Terminal so its progress is visible (the owner 2026-11-17 A); Redux
                   restarts on this list afterwards (resume token "pkgs"). */
                pkg_resume_row = pkg_index;
                if (pkgs_write_script(pkg_index, pkg_remove, PKGS_SCRIPT) == 0) {
                    resume_save_pkgs();
                    if (launcher_start_app(term_path(), "HOME=/root", "--hold -e /bin/bash " PKGS_SCRIPT) == 0) {
                        char d[160];
                        snprintf(d, sizeof d, "Package %s\n\n%s in the terminal; press a button there when it is done.",
                                 pkgs_name(pkg_index), pkg_remove ? "Removing" : "Installing");
                        ui_busy_full("Packages", d);
                        should_exit = 1;
                    } else {
                        resume_clear();
                        stock_started = 1;
                        snprintf(stock_msg, sizeof stock_msg, "Could not start the terminal.");
                    }
                } else {
                    stock_started = 1;
                    snprintf(stock_msg, sizeof stock_msg, "Could not write %s.", PKGS_SCRIPT);
                }
            } else if (screen == SCREEN_RESET_CONFIRM) {
                reset_all();
                stock_started = 1;
                snprintf(stock_msg, sizeof stock_msg, "Done: Redux settings are back to defaults. B: back");
            } else if (screen == SCREEN_STOCK_CONFIRM) {
                ui_busy("Restoring stock menu", NULL);
                int rc = stock_restore();
                if (rc == 0) {
                    stock_started = 1;
                    snprintf(stock_msg, sizeof stock_msg, "rebooting");
                } else if (rc == -2) {
                    snprintf(stock_msg, sizeof stock_msg, "no dmenu_ln.bak; refusing");
                } else {
                    snprintf(stock_msg, sizeof stock_msg, "restore failed");
                }
            } else {
                int rc = (screen == SCREEN_RESTART_CONFIRM) ? power_reboot() : power_poweroff();
                stock_started = 1;
                snprintf(stock_msg, sizeof stock_msg, "%s",
                         rc == 0 ? (screen == SCREEN_RESTART_CONFIRM ? "restarting" : "powering off")
                                 : "failed");
            }
        }
        dirty = 1;
    }
    if (screen == SCREEN_ENG) dirty = 1;   /* live read-outs: redraw on every wake (about 1 s) */
    char c[8];
    platform_clock(c, sizeof c);
    if (strcmp(c, last_clock) != 0) dirty = 1;
}

uint32_t ui_wait_ms(void) {
    if (vol_until || reread_until || dev_wait_until) return 100;
    if (screen == SCREEN_ENG && eng_tab == ENG_INPUT) return 100;   /* live stick values */
    if (a_down_at && (screen == SCREEN_ENG_CONFIRM || screen == SCREEN_STOCK_CONFIRM
        || screen == SCREEN_RESTART_CONFIRM || screen == SCREEN_POWEROFF_CONFIRM
        || screen == SCREEN_BOOT_CONFIRM
        || screen == SCREEN_RESET_CONFIRM || screen == SCREEN_UPDATE_CONFIRM || screen == SCREEN_PKG_CONFIRM))
        return HOLD_WAIT_MS;
    return IDLE_WAIT_MS;
}

static char status_text[64];   /* battery, clock: the Setup frame's title row */

static void draw_status(int wifi, int cpu_temp) {
    char clock[8], s[64];
    platform_clock(clock, sizeof clock);
    snprintf(last_clock, sizeof last_clock, "%s", clock);
    int n = snprintf(s, sizeof s, "BAT %d%%", platform_battery_percent());
    if (platform_battery_charging()) n += snprintf(s + n, sizeof s - n, " CHG");
    if (wifi && platform_wifi_connected()) n += snprintf(s + n, sizeof s - n, " WIFI");
    if (cpu_temp) n += snprintf(s + n, sizeof s - n, " CPU %dC", platform_cpu_temp_c());
    if (vol_until) n += snprintf(s + n, sizeof s - n, " VOL %d", volume_get());
    if (platform_hot()) n += snprintf(s + n, sizeof s - n, " HOT");   /* heat guard capped the CPU */
    snprintf(s + n, sizeof s - n, " %s", clock);
    grid_puts_right(ROW_TITLE, s);
    snprintf(status_text, sizeof status_text, "%s", s + (s[0] == ' '));
}

static void frame(const char *title, const char *help, int wifi, int cpu_temp) {
    grid_clear();
    grid_puts(0, ROW_TITLE, title, 0);
    draw_status(wifi, cpu_temp);
    grid_box();
    grid_puts(0, ROW_HELP, help, 0);
    grid_set_frame_text(title, status_text, help, NULL);
}

/* Setup frame only: the page name in the title (default: the classic title) and the note line. */
static void frame_extra(const char *page, const char *help, const char *note) {
    grid_set_frame_text(page, status_text, help, note);
}

static void body(int line, const char *text) { grid_puts(1, ROW_BODY0 + line, text, 0); }

/* "  [" starts at column 1, so the 40 fill cells are columns BAR_C0..BAR_C0+39.
 * The filled run is drawn as inverted blanks, which grid_present paints in the
 * accent colour -- the same colour as the selection bar. */
#define BAR_WIDTH 40
#define BAR_C0    4

static void draw_hold_bar(int line, uint32_t total_ms) {
    int filled = total_ms ? (int)(hold_ms * (uint32_t)BAR_WIDTH / total_ms) : 0;
    if (filled > BAR_WIDTH) filled = BAR_WIDTH;
    char bar[3 + BAR_WIDTH + 2];
    int n = snprintf(bar, sizeof bar, "  [");
    for (int i = 0; i < BAR_WIDTH; i++) bar[n++] = ' ';
    bar[n++] = ']';
    bar[n] = '\0';
    body(line, bar);
    if (filled > 0) grid_invert(ROW_BODY0 + line, BAR_C0, BAR_C0 + filled - 1);
}

static void list(int first_line, const char *const *items, int n) {
    int window = n < list_window() ? n : list_window();
    for (int i = 0; i < window; i++) {
        int idx = scroll + i;
        char line[GRID_COLS];
        snprintf(line, sizeof line, "   %s", items[idx]);
        body(first_line + i, line);
        if (idx == selected) grid_invert(ROW_BODY0 + first_line + i, 1, GRID_COLS - 2);
    }
}

/* Same bar, but the strings come from the scanner (systems or one system's ROMs). */
static void list_scanned(int first_line, int systems) {
    int n = systems ? romscan_systems() : romscan_roms(sys_index);
    int window = n < list_window() ? n : list_window();
    for (int i = 0; i < window; i++) {
        int idx = scroll + i;
        const char *text = systems ? romscan_title(idx) : romscan_rom_name(sys_index, idx);
        int fav = !systems && favorites_find(romscan_rom_path(sys_index, idx)) >= 0;
        char line[GRID_COLS];
        snprintf(line, sizeof line, " %c %s", fav ? '*' : ' ', text);
        body(first_line + i, line);
        if (idx == selected) grid_invert(ROW_BODY0 + first_line + i, 1, GRID_COLS - 2);
    }
}

/* BIOS-style tab bar on body row 0, a rule on row 1. The active tab, padded by one space on each
   side, is inverted in the accent colour (grid_dump shows that padding as "\u2593"). */
static void draw_eng_tabs(void) {
    char line[GRID_COLS * 3] = " ";
    int col = 2, active_c0 = 0, active_c1 = 0;   /* body text starts at column 1, plus the lead space */
    for (int i = 0; i < ENG_TAB_COUNT; i++) {
        int w = (int)strlen(eng_tabs[i]) + 2;
        if (i == (int)eng_tab) { active_c0 = col; active_c1 = col + w - 1; }
        strcat(line, " ");
        strcat(line, eng_tabs[i]);
        strcat(line, " ");
        col += w;
    }
    body(0, line);
    grid_invert(ROW_BODY0, active_c0, active_c1);
    char rule[GRID_COLS * 3] = "";
    for (int c = 1; c < GRID_COLS - 1; c++) strcat(rule, "\u2500");
    grid_puts(1, ROW_BODY0 + 1, rule, 0);
}

/* F5 step 1: every value is read live from the platform layer; nothing here writes. */
static int soc_max_c = -1;   /* highest SoC temperature seen while Engineering was open */

static void fmt_x10(char *out, size_t n, int x10) {
    if (x10 < 0) snprintf(out, n, "--");
    else snprintf(out, n, "%d.%d C", x10 / 10, x10 % 10);
}

static void draw_eng_tab_body(void) {
    char t[GRID_COLS * 2];
    if (eng_tab == ENG_CPU) {
        eng_cpu_t c;
        platform_cpu_info(&c);
        int ed = eng_editing;
        if (ed && eng_row == ENG_ROW_GOV && eng_pick < c.n_govs)
            snprintf(t, sizeof t, "  Governor:     < %s >", c.govs[eng_pick]);
        else snprintf(t, sizeof t, "  Governor:     %s", c.governor[0] ? c.governor : "unknown");
        body(2, t);
        if (ed && eng_row == ENG_ROW_MIN && eng_pick < c.n_opps)
            snprintf(t, sizeof t, "  Min freq:     < %d MHz >", c.opps_mhz[eng_pick]);
        else if (c.min_mhz >= 0) snprintf(t, sizeof t, "  Min freq:     %d MHz", c.min_mhz);
        else snprintf(t, sizeof t, "  Min freq:     unknown");
        body(3, t);
        if (ed && eng_row == ENG_ROW_MAX && eng_pick < c.n_opps)
            snprintf(t, sizeof t, "  Max freq:     < %d MHz >", c.opps_mhz[eng_pick]);
        else if (c.max_mhz >= 0) snprintf(t, sizeof t, "  Max freq:     %d MHz", c.max_mhz);
        else snprintf(t, sizeof t, "  Max freq:     unknown");
        body(4, t);
        snprintf(t, sizeof t, "  Current:      %d MHz", platform_cpu_cur_mhz(0)); body(5, t);
        body(7, "  Per-core:");
        for (int k = 0; k < 4; k++) {
            snprintf(t, sizeof t, "    cpu%d  %d MHz   %s", k, platform_cpu_cur_mhz(k),
                     k == 0 ? "online (always on)" : platform_cpu_online(k) ? "online" : "offline");
            body(8 + k, t);
        }
        body(13, "  OPP table (read from the chip):");
        if (c.n_opps == 0) {
            body(14, "    unknown");
        } else {
            int len = snprintf(t, sizeof t, "    ");
            for (int k = 0; k < c.n_opps && len < (int)sizeof t - 8; k++)
                len += snprintf(t + len, sizeof t - (size_t)len, "%s%d", k ? " / " : "", c.opps_mhz[k]);
            body(14, t);
        }
        int ps = platform_eng_profile_state();
        body(16, ps == 1 ? "  Profile:      saved (applied at start; two failed starts set it aside)"
               : ps == 2 ? "  Profile:      set aside after two failed starts (stock settings)"
                         : "  Profile:      none (stock settings)");
        body(17, "  Changes apply now and are lost at restart unless saved. Every change is logged.");
        static const int row_line[ENG_ROW_COUNT] = { 2, 3, 4, 9, 10, 11 };
        grid_invert(ROW_BODY0 + row_line[eng_row], 1, GRID_COLS - 2);
    } else if (eng_tab == ENG_BATTERY) {
        int ma = platform_battery_ma();
        int soc = platform_cpu_temp_c();
        if (soc > soc_max_c) soc_max_c = soc;
        snprintf(t, sizeof t, "  Capacity:     %d %%", platform_battery_percent()); body(2, t);
        snprintf(t, sizeof t, "  Voltage:      %d.%02d V", platform_battery_mv() / 1000,
                 (platform_battery_mv() % 1000) / 10); body(3, t);
        if (platform_battery_ma_known()) {
            snprintf(t, sizeof t, "  Current:     %s%d mA", ma < 0 ? "-" : " ", ma < 0 ? -ma : ma); body(4, t);
            snprintf(t, sizeof t, "  Status:       %s", ma < 0 ? "Discharging" : "Charging"); body(5, t);
        } else {
            /* Stock PMIC exposes no current: use the status file instead. */
            body(4, "  Current:      unknown");
            snprintf(t, sizeof t, "  Status:       %s",
                     platform_battery_charging() ? "Charging" : "Discharging"); body(5, t);
        }
        eng_batt_t bx;
        platform_battery_extra(&bx);
        /* same rule as the Status line above */
        int chg = platform_battery_ma_known() ? ma >= 0 : platform_battery_charging();
        int secs = chg ? bx.time_to_full_s : bx.time_to_empty_s;
        if (secs > 0) snprintf(t, sizeof t, "  %-14s~%d h %02d m   (PMIC estimate)", chg ? "To full:" : "Time left:",
                               secs / 3600, (secs / 60) % 60);
        else snprintf(t, sizeof t, "  %-14sunknown", chg ? "To full:" : "Time left:");
        body(6, t);
        body(7, "  Temperature:  unknown   (no sensor: the PMIC value is a fixed dummy)");
        snprintf(t, sizeof t, "  SoC temp:     %d C", soc); body(9, t);
        snprintf(t, sizeof t, "  Max seen:     %d C   (SoC, while this screen was open)", soc_max_c);
        body(10, t);
        body(12, "  Stock battery-temperature protection: off (pmu_bat_temp_enable = 0).");
        body(13, "  Redux heat guard: CPU >= 75 C for 30 s caps it at 1200 MHz until below 65 C;");
        body(14, "                    >= 90 C for 10 s saves and powers off. Charging is not touched.");
        body(15, platform_hot() ? "  Guard state:  CAPPED (HOT)" : "  Guard state:  normal");
    } else if (eng_tab == ENG_GPU) {
        eng_gpu_t g;
        if (platform_gpu_info(&g) != 0) { body(2, "  No GPU frequency control found (/sys/class/devfreq/gpu)."); return; }
        snprintf(t, sizeof t, "  Governor:     %s", g.governor); body(2, t);
        snprintf(t, sizeof t, "  Current:      %d MHz", g.cur_mhz); body(3, t);
        snprintf(t, sizeof t, "  Min / max:    %d / %d MHz   (the stock driver reads 0 here)", g.min_mhz, g.max_mhz); body(4, t);
        body(6, "  Speeds (read from the driver):");
        int len = snprintf(t, sizeof t, "    ");
        for (int k = 0; k < g.n_freqs && len < (int)sizeof t - 8; k++)
            len += snprintf(t + len, sizeof t - (size_t)len, "%s%d", k ? " / " : "", g.freqs_mhz[k]);
        body(7, g.n_freqs ? t : "    unknown");
        body(9, "  Read-only. Pinning the GPU speed waits for a test on the device.");
    } else if (eng_tab == ENG_INPUT) {
        body(2, "  Press any button: it lights up while held. L1/R1 change tab, B exits, M goes to Main.");
        static const logical_button_t grid_rows[5][4] = {
            { LB_UP, LB_DOWN, LB_LEFT, LB_RIGHT }, { LB_A, LB_B, LB_X, LB_Y },
            { LB_L1, LB_R1, LB_L2, LB_R2 }, { LB_L3, LB_R3, LB_START, LB_SELECT },
            { LB_MENU, LB_VOL_UP, LB_VOL_DOWN, LB_NONE } };
        for (int r = 0; r < 5; r++)
            for (int c = 0; c < 4; c++) {
                logical_button_t b = grid_rows[r][c];
                if (b == LB_NONE) continue;
                int col = 4 + c * 12, line = 4 + r * 2;
                char cell[16];
                snprintf(cell, sizeof cell, "[ %-6s ]", lb_name(b));
                grid_puts(1 + col, ROW_BODY0 + line, cell, 0);
                if (in_held[b]) grid_invert(ROW_BODY0 + line, 1 + col, 1 + col + 9);
            }
        int st[4];
        platform_sticks(st);
        snprintf(t, sizeof t, "  Left stick   X %+5d  Y %+5d      Right stick   X %+5d  Y %+5d   (-4096..+4096)",
                 st[0], st[1], st[2], st[3]);
        body(13, t);
        body(14, "  Last events (newest first). The sticks also show as Up/Down/Left/Right:");
        for (int k = 0; k < in_log_n; k++) {
            snprintf(t, sizeof t, "    %.31s", in_log[k]);
            body(15 + k, t);
        }
        body(23, "  Raw key codes: Apps > Input Test (evtest).");
    } else if (eng_tab == ENG_UPDATE) {
        buildhist_entry_t g, h[BUILDHIST_MAX];
        snprintf(t, sizeof t, "  Current build:       %s", REDUX_BUILD); body(2, t);
        if (platform_last_good(&g) == 0) snprintf(t, sizeof t, "  Last known working:  %s   (%s)", g.sha, g.when);
        else snprintf(t, sizeof t, "  Last known working:  none recorded yet");
        body(3, t);
        body(5, "  [ Check for the newest dev build ]");
        if (upd_row == 0) grid_invert(ROW_BODY0 + 5, 1, 38);
        body(7, "  History (newest first)   Build     Installed          Reached menu   How");
        int n = platform_build_history(h, BUILDHIST_MAX);
        if (n == 0) body(8, "    none yet: a build is recorded when it reaches the main menu");
        for (int k = 0; k < n; k++) {
            snprintf(t, sizeof t, "                           %-9.9s %-18.18s %-14s %-9.9s%s", h[k].sha, h[k].when,
                     h[k].menu ? "yes" : "no", h[k].how, !strcmp(h[k].sha, REDUX_BUILD) ? " (running)" : "");
            body(8 + k, t);
            if (upd_row == k + 1) grid_invert(ROW_BODY0 + 8 + k, 1, GRID_COLS - 2);
        }
        body(19, "  Up/Down: pick.  A on Check: download (Wi-Fi).  A on a working build: roll back.");
        body(20, "  Both end with a 3 s hold, then a reboot.");
    } else if (eng_tab == ENG_STORAGE) {
        eng_mount_t m[ENG_MAX_MOUNTS];
        platform_mounts(m);
        snprintf(t, sizeof t, "  %-13s %-17s %-6s %-4s %9s  %9s", "Mount", "Device", "Type", "Mode", "Size MB", "Free MB");
        body(2, t);
        for (int k = 0; k < ENG_MAX_MOUNTS; k++) {
            if (!m[k].found) snprintf(t, sizeof t, "  %-13.13s not mounted", m[k].mount);
            else snprintf(t, sizeof t, "  %-13.13s %-17.17s %-6.6s %-4s %9lld  %9lld", m[k].mount, m[k].dev,
                          m[k].fstype, m[k].ro ? "ro" : "rw", m[k].size_mb, m[k].free_mb);
            body(3 + k, t);
        }
        body(9, "  A: check all (fsck -n: read-only, never repairs; mounted, so results are a hint)");
        if (fsck_done) {
            body(11, "  Last check:");
            for (int k = 0; k < ENG_MAX_MOUNTS; k++) {
                int rc = fsck_rc[k];
                const char *r = rc == -1 ? "not mounted" : rc == 0 ? "clean"
                              : rc == 1 ? "issues reported (nothing changed; FAT: often the in-use flag)"
                              : rc == 4 ? "problems found (nothing changed)"
                              : rc == 8 ? "fsck could not check it" : rc == 127 ? "fsck not installed" : "see /tmp/redux-fsck.txt";
                snprintf(t, sizeof t, "    %-13.13s %s (exit %d)", m[k].mount, r, rc);
                body(12 + k, t);
            }
        }
    } else if (eng_tab == ENG_LOGS) {
        static const char *src[3] = { "redux.log", "eng-writes.log", "dmesg" };
        char lines[18][ENG_LOG_COLS];
        int n = platform_log_tail(eng_log_src, lines, 18);
        snprintf(t, sizeof t, "  %s (last %d lines)   Left/Right: other log", src[eng_log_src], n); body(2, t);
        for (int k = 0; k < n; k++) {
            snprintf(t, sizeof t, "  %.84s", lines[k]);
            body(4 + k, t);
        }
    } else if (eng_tab == ENG_THERMAL) {
        eng_zone_t z[ENG_MAX_ZONES];
        int n = platform_thermal_zones(z, ENG_MAX_ZONES);
        if (n == 0) body(2, "  No thermal zones found.");
        for (int k = 0; k < n && k < 16; k++) {
            char temp[16];
            fmt_x10(temp, sizeof temp, z[k].temp_x10);
            int len = snprintf(t, sizeof t, "  %-20.20s %8s", z[k].type, temp);
            for (int j = 0; j < z[k].n_trips && len < 80; j++) {
                char tt[16];
                fmt_x10(tt, sizeof tt, z[k].trips[j].temp_x10);
                len += snprintf(t + len, sizeof t - (size_t)len, "%s%.10s %s",
                                j ? ", " : "   trips: ", z[k].trips[j].type, tt);
            }
            if (len > GRID_COLS - 3) t[GRID_COLS - 3] = '\0';
            body(2 + k, t);
        }
        body(19, "  Trip points are read-only. The critical trip is never changed.");
    } else if (eng_tab == ENG_DISPLAY) {
        int lvl = brightness_get();
        body(2, "  Panel:        720 x 480, parallel RGB (device tree)");
        body(3, "  Refresh:      59.16 Hz   (26 MHz / 820 x 536, device tree)");
        snprintf(t, sizeof t, "  Brightness:   level %d of %d   (/dev/disp value %d)",
                 lvl, BRIGHTNESS_MAX, brightness_disp_value(lvl));
        body(4, t);
        body(6, "  A: LED and rumble test (red LED, green LED off, rumble; ends with the green LED on)");
    } else {
        sysinfo_row_t rows[SYSINFO_MAX_ROWS];
        int n = sysinfo_collect(rows, SYSINFO_MAX_ROWS);
        for (int k = 0; k < n && k < 18; k++) {
            snprintf(t, sizeof t, "  %-14.14s %.40s", rows[k].label, rows[k].value);
            body(2 + k, t);
        }
    }
}

/* App Center layout: list in columns 1..APPS_PANE_DIV-2, a divider, the Item Help pane after it. */
#define APPS_PANE_DIV 50
#define APPS_PANE_COL (APPS_PANE_DIV + 2)
#define APPS_PANE_W   (GRID_COLS - 1 - APPS_PANE_COL)
#define APPS_NAME_W   36

/* Word-wrap text into the pane from body line `line` (after `lead` on the first line), `indent` cells
   in on later lines; hi = value in the heading colour. Breaks at spaces, or after a '/' in a path;
   a word longer than a line is cut. Returns the next free line. */
static int pane_wrap(int line, const char *lead, const char *text, int indent, int hi) {
    int col0 = APPS_PANE_COL, w = APPS_PANE_W, max = list_window();
    char out[GRID_COLS];
    int first = 1;
    const char *p = text ? text : "";
    do {
        int pre = first ? (lead ? (int)strlen(lead) : 0) : indent, avail = w - pre, len = 0, last_sp = -1, last_sl = -1;
        while (p[len] && len < avail) { if (p[len] == ' ') last_sp = len; else if (p[len] == '/') last_sl = len; len++; }
        int take = len, skip = 0;
        if (p[len] && last_sp > 0 && last_sp >= last_sl) { take = last_sp; skip = 1; }
        else if (p[len] && last_sl > 0) take = last_sl + 1;   /* paths break after a slash */
        if (line >= max) return line;
        snprintf(out, sizeof out, "%*s%.*s", pre, first && lead ? lead : "", take, p);
        grid_puts(col0, ROW_BODY0 + line, out, 0);
        if (hi) grid_highlight(ROW_BODY0 + line, col0 + (first && lead ? (int)strlen(lead) : pre), GRID_COLS - 2);
        line++;
        p += take + skip;
        while (*p == ' ') p++;
        first = 0;
    } while (*p);
    return line;
}

/* The Item Help pane for app id; returns the body lines it uses. */
static int apps_pane(int id) {
    int line = 0;
    grid_puts(APPS_PANE_COL, ROW_BODY0 + line, "Item Help", 0);
    grid_highlight(ROW_BODY0 + line++, APPS_PANE_COL, GRID_COLS - 2);
    char rule[3 * GRID_COLS] = "";
    for (int i = 0; i < APPS_PANE_W - 1; i++) strcat(rule, "\u2500");
    grid_puts(APPS_PANE_COL, ROW_BODY0 + line, rule, 0);
    grid_highlight(ROW_BODY0 + line++, APPS_PANE_COL, GRID_COLS - 2);
    line = pane_wrap(line, NULL, apps_help(id), 0, 0);
    line++;
    line = pane_wrap(line, "Status: ", apps_status(id), 8, 0);
    int card = apps_card(id);
    if (card) {
        char c[8];
        snprintf(c, sizeof c, "TF%d", card);
        line = pane_wrap(line, "Card:   ", c, 8, 1);
    } else line = pane_wrap(line, "Card:   ", "none (on the device)", 8, 0);
    const char *where = apps_where(id);
    if (where[0]) line = pane_wrap(line, "Path:   ", where, 8, 1);
    if (apps_launchable(id)) line = pane_wrap(line + 1, NULL, "Returns to Redux when the app exits.", 0, 0);
    return line;
}

void ui_draw(void) {
    char t[GRID_COLS];
    if (scheme_index != SCHEME_CUSTOM) scheme_colors();   /* a reset or a colour row may have pushed others */
    switch (screen) {
    case SCREEN_MAIN: {
        char id[32], title[GRID_COLS];
        snprintf(id, sizeof id, REDUX_ID_FMT, REDUX_BUILD);
        snprintf(title, sizeof title, "RG34XXSP Redux  %s", id);
        frame(title, "A:Select  M:Menu  Start:Search", 1, 0);   /* no B: nothing to go back to (the owner 2026-11-17) */
        if (grid_skin() == GRID_SKIN_SETUP) {
            /* Setup Utility: two columns of six with a ► on items that open a page, one blank row above. */
            for (int i = 0; i < COUNT(main_items); i++) {
                char line[GRID_COLS];
                int leaf = i == MAIN_RESTART || i == MAIN_POWEROFF;
                snprintf(line, sizeof line, "   %s %s", leaf ? " " : "\u25BA", main_items[i]);
                body(1 + i, line);
                if (i == selected) grid_invert(ROW_BODY0 + 1 + i, 1, GRID_COLS - 2);
            }
            grid_set_columns(1, MAIN_LEFT_ROWS);
            snprintf(title, sizeof title, "%s", id);
            frame_extra(title, "A:Open  M:Menu  \u2191\u2193\u2190\u2192:Select Item  Start:Search",
                        apps_msg[0] ? apps_msg : main_notes[selected]);
        } else {
            list(0, main_items, COUNT(main_items));
            if (apps_msg[0]) body(COUNT(main_items) + 1, apps_msg);
        }
        break;
    }
    case SCREEN_ROMS:
        snprintf(t, sizeof t, "Game Room > Systems > %s", romscan_title(sys_index));
        frame(t, "A:Launch  B:Back  X:Favorite  Y:Info  Start:Search  Select:Random  Left/Right:Page", 1, 0);
        body(0, fav_msg[0] ? fav_msg : "  Search: _");
        list_scanned(2, 0);
        {
            int n = romscan_roms(sys_index);
            int window = n < list_window() ? n : list_window();
            body(2 + window, "   ...");
        }
        break;
    case SCREEN_FAVS: {
        frame("Game Room > Favorites", "A:Launch  B:Back  X:Remove  Left/Right:Page", 1, 0);
        int n = favorites_count();
        body(0, fav_msg[0] ? fav_msg : "  One list for both cards. X on a game adds it.");
        if (n == 0) { body(2, "   (no favorites yet)"); break; }
        int window = n < list_window() ? n : list_window();
        for (int i = 0; i < window; i++) {
            int idx = scroll + i;
            const char *key = favorites_key(idx);
            int si = romscan_index_of(key);
            const char *sys = (si >= 0 && strcmp(romscan_key(si), key) == 0) ? romscan_title(si) : key;
            char line[GRID_COLS];
            snprintf(line, sizeof line, "   %-48.48s %.20s  %s", favorites_name(idx), sys,
                     card_of(favorites_path(idx)));
            body(2 + i, line);
            if (idx == selected) grid_invert(ROW_BODY0 + 2 + i, 1, GRID_COLS - 2);
        }
        break;
    }
    case SCREEN_CARDS: {
        static const char *const cards[2] = {
            "TF1   Roms card      (" ROMSCAN_TF1 ")",
            "TF2   Second card    (" ROMSCAN_TF2 ")" };
        frame("Game Room > Card", "A:Enter  B:Back  X:Favorites", 1, 0);
        list(0, cards, 2);
        break;
    }
    case SCREEN_SYSTEMS:
        frame(romscan_card() == 0 ? "Game Room > TF1 > Systems"
              : romscan_card() == 1 ? "Game Room > TF2 > Systems" : "Game Room > Systems",
              "A:Enter  B:Back  X:Favorites  Left/Right:Page", 1, 0);
        if (romscan_systems() == 0) body(0, "   (no ROMs)");
        else list_scanned(0, 1);
        break;
    case SCREEN_APPS: {
        /* App Center (ReduxOS assets/brand/ui/menu-appcenter.png): the list on the left with a
           [TF1]/[TF2] tag on apps that live on or read from a card, and the Item Help pane on the
           right for the selected row. Cells, not render-time, so both looks and grid_dump show it. */
        int n = apps_count(), window = n < list_window() ? n : list_window();
        frame("Apps", "A:Launch  B:Back  Y:Rescan cards", 1, 0);
        for (int i = 0; i < window; i++) {
            int idx = scroll + i, id = apps_list_id(idx), card = apps_card(id);
            char line[GRID_COLS], tag[8] = "";
            if (card) snprintf(tag, sizeof tag, "[TF%d]", card);
            snprintf(line, sizeof line, "   %-*.*s %s", APPS_NAME_W, APPS_NAME_W, apps_name(id), tag);
            body(i, line);
            if (idx == selected) grid_invert(ROW_BODY0 + i, 1, APPS_PANE_DIV - 2);
        }
        int pane = n > 0 ? apps_pane(apps_list_id(selected)) : 0;
        int rows = window > pane ? window : pane;
        if (rows < 12) rows = 12;
        if (rows > list_window()) rows = list_window();
        for (int i = 0; i < rows; i++) grid_puts(APPS_PANE_DIV, ROW_BODY0 + i, "\u2502", 0);
        if (n == 0) body(0, "   (no apps)");
        if (apps_msg[0]) body(rows < list_window() ? rows : list_window() - 1, apps_msg);
        if (grid_skin() == GRID_SKIN_SETUP) {
            char note[GRID_COLS];
            int on_card = apps_card_count();
            if (on_card) snprintf(note, sizeof note, "%d apps, %d on the card  (read-only scan)", n, on_card);
            else snprintf(note, sizeof note, "%d apps on this device", n);
            frame_extra("App Center", "B:Back  A:Launch  \u2191\u2193:Select App  Y:Rescan cards", note);
        }
        break;
    }
    case SCREEN_SETTINGS:
        frame("Settings", "A:Enter  B:Back  M:Menu", 1, 0);
        {
            char rows[COUNT(settings_items)][40];
            const char *show[COUNT(settings_items)];
            for (int i = 0; i < COUNT(settings_items); i++) {
                if (i == SETTINGS_SSH || i == SETTINGS_SMB)
                    snprintf(rows[i], sizeof rows[i], "%-15s %s", settings_items[i],
                             netsvc_get(i == SETTINGS_SSH ? NETSVC_SSH : NETSVC_SMB) ? "On" : "Off");
                else if (i == SETTINGS_BT_RADIO)
                    snprintf(rows[i], sizeof rows[i], "%-15s %s", settings_items[i], btchip_enabled() ? "On" : "Off");
                else if (i == SETTINGS_OSK)
                    snprintf(rows[i], sizeof rows[i], "%-15s %s", settings_items[i], oskd_enabled() ? "On" : "Off");
                else snprintf(rows[i], sizeof rows[i], "%s", settings_items[i]);
                show[i] = rows[i];
            }
            list(0, show, COUNT(settings_items));
        }
        /* Right under the list (12 lines), so Settings still fits with everything Large. */
        if (apps_msg[0]) body(COUNT(settings_items), apps_msg);
        break;
    case SCREEN_DEVICE:
        frame("Settings > Device", "Left/Right:Value  A:Apply  B:Back  M:Menu", 1, 0);
        {
            char rows[DEVSET_MAX][64];
            const char *show[DEVSET_MAX];
            for (int i = 0; i < dev_n; i++) {
                int pending = i == dev_choice_row && dev_pick >= 0 &&
                              strcmp(dev_choice[dev_pick], dev_rows[i].value) != 0;
                snprintf(rows[i], sizeof rows[i], "%-17s < %s >%s", devset_label(dev_rows[i].key),
                         dev_value_shown(i), pending ? " *" : "");
                show[i] = rows[i];
            }
            list(0, show, dev_n);
            body(dev_n + 1, dev_msg[0] ? dev_msg : "  Applied by ReduxOS as root; kept across restarts.");
        }
        break;
    case SCREEN_AUDIO:
        frame("Settings > Audio", "A:Open  B:Back  M:Menu", 1, 0);
        list(0, audio_items, COUNT(audio_items));
        body(COUNT(audio_items) + 1, apps_msg[0] ? apps_msg : "  Stock terminal tools. MENU quits back to Redux.");
        break;
    case SCREEN_UI: {
        frame("Settings > UI", "Up/Down:Select  Left/Right:Change  A:Open  B:Back  M:Menu", 1, 0);
        char line[GRID_COLS];
        for (int i = 0; i < UI_ROWS; i++) {
            char val[40];
            if (i == UI_ROW_BRIGHT) {
                /* ten cells, two levels each: short enough for Largest (44 characters) */
                int lvl = brightness_get(), n = 0;
                val[n++] = '[';
                for (int k = 0; k < BRIGHTNESS_MAX / 2; k++) val[n++] = k < (lvl + 1) / 2 ? '#' : '.';
                snprintf(val + n, sizeof val - n, "] %2d/%d", lvl, BRIGHTNESS_MAX);
            } else if (i == UI_ROW_TIMEOUT) {
                int mins = screentimeout_minutes();
                if (mins) snprintf(val, sizeof val, "%d min", mins);
                else      snprintf(val, sizeof val, "Off");
            } else if (i == UI_ROW_FONT)   snprintf(val, sizeof val, "%s", font_name(font_current()));
            else if (i == UI_ROW_ACCENT)   snprintf(val, sizeof val, "%s", presets[theme_index].name);
            else if (i == UI_ROW_SCHEME)   snprintf(val, sizeof val, "%s", schemes[scheme_index].name);
            else if (i != UI_ROW_RESET)    snprintf(val, sizeof val, "%s", uistyle_value_name(ui_row_item[i]));
            if (i == UI_ROW_RESET) snprintf(line, sizeof line, "  [ %s ]", ui_row_label[i]);
            else snprintf(line, sizeof line, "  %-18s < %s >", ui_row_label[i], val);
            body(i, line);
        }
        grid_invert(ROW_BODY0 + selected, 1, GRID_COLS - 2);
        static const char *const help[UI_ROWS] = {
            "  Saved. Never goes fully dark.",
            "  Idle in this menu that long: sleep. Power wakes.",
            "  Abc 123 \u250c\u2500\u2500\u2500\u2510 \u2593\u2593\u2593  Same layout in every font.",
            "  Selection bar colour. A: the full list.",
            "  Text inside the window. Skips the window colour.",
            "  Title and help lines. Skips black.",
            "  Window background. Skips the menu text colour.",
            "  Large: twice as tall.",
            "  Large: twice as tall.",
            "  Large: twice as tall. Largest: also twice as wide.",
            "  A: all three sizes back to Default. Too big for a screen: one size smaller there.",
            "  The whole menu's colours at once. Custom: the colour rows above." };
        /* Right under the rows when there is room (not with header, footer and window all Large: 12 rows). */
        if (grid_body_capacity() > UI_ROWS) body(UI_ROWS, ui_msg[0] ? ui_msg : help[selected]);
        break;
    }
    case SCREEN_UI_COLORS: {
        frame("Settings > UI > Accent Color", "A:Select  B:Back  M:Menu", 1, 0);
        for (int i = 0; i < N_PRESETS; i++) {
            char line[80];
            snprintf(line, sizeof line, "  %s%s", presets[i].name,
                     i == theme_index ? "  (current)" : "");
            body(i, line);
            if (i == selected) grid_invert(ROW_BODY0 + i, 0, 1);
        }
        body(N_PRESETS + 1, "  Black background, white text, one accent.");
        body(N_PRESETS + 2, "  VGA: the 16 standard text colours, without black (it would hide the pointer).");
        body(N_PRESETS + 3, "  Saved. Survives reboot on the device.");
        break;
    }
    case SCREEN_INTERNET:
        frame("Internet", "A:Enter  B:Back", 1, 0);
        list(0, internet_items, COUNT(internet_items));
        break;
    case SCREEN_ENG_CONFIRM: {
        frame("[ENGINEERING]", "Hold A 3s:Enter  B:Back", 0, 1);
        body(0, "  Engineering Mode shows live CPU, GPU, thermal and power controls.");
        body(1, "  Changes apply live and are only kept if you choose \"Save as profile\".");
        body(3, "  Hold A for 3 seconds to enter. Release to cancel.");
        draw_hold_bar(5, HOLD_TO_ENTER_MS);
        break;
    }
    case SCREEN_ENG:
        frame("[ENGINEERING]",
              eng_tab != ENG_CPU ? "L1/R1:Tab  B:Exit  X:Save profile  Y:Remove profile"
              : eng_editing      ? "Left/Right:Value  A:Apply  B:Cancel"
                                 : "Up/Down:Row  A:Edit  L1/R1:Tab  B:Exit  X:Save profile  Y:Remove", 0, 1);
        draw_eng_tabs();
        draw_eng_tab_body();
        if (eng_msg[0]) { snprintf(t, sizeof t, "  %.80s", eng_msg); body(24, t); }
        break;
    case SCREEN_WIFI: {
        frame("Wi-Fi", "A:Select  B:Back  Y:Scan", 1, 0);
        int n = wifi_count();
        int window = n < list_window() ? n : list_window();
        for (int i = 0; i < window; i++) {
            int idx = scroll + i;
            const wifi_ap_t *ap = wifi_ap(idx);
            char line[GRID_COLS];
            if (!ap) continue;
            snprintf(line, sizeof line, "   %-24.24s %3d  %.12s",
                     ap->ssid, ap->signal, ap->security);
            body(i, line);
            if (idx == selected) grid_invert(ROW_BODY0 + i, 1, GRID_COLS - 2);
        }
        if (wifi_truncated()) body(window < 22 ? window : 21, "   (list truncated)");
        if (wifi_msg[0]) {
            char line[GRID_COLS];
            snprintf(line, sizeof line, "  %s", wifi_msg);
            body(22, line);
        }
        break;
    }
    case SCREEN_WIFI_RESULT: {
        frame(wifi_result_ok ? "Connected" : "Not connected",
              wifi_result_ok ? "B:Back" : "A:Retry  B:Back", 1, 0);
        char line[GRID_COLS];
        snprintf(line, sizeof line, "  Network:  %.48s", wifi_result_ssid);
        body(0, line);
        body(1, wifi_result_ok ? "  Status:   connected" : "  Status:   failed");
        if (wifi_result_ok) {
            const char *ip = wifi_last_ip();
            snprintf(line, sizeof line, "  IP:       %.48s", (ip && ip[0]) ? ip : "none");
            body(2, line);
        } else {
            const char *why = wifi_last_reason();
            snprintf(line, sizeof line, "  Reason:   %.60s", (why && why[0]) ? why : "failed");
            body(2, line);
        }
        break;
    }
    case SCREEN_SYSTEM_DEFAULTS:
        frame("System Defaults", "A:Select  B:Back", 1, 0);
        for (int i = 0; i < N_SYSTEM_ROWS; i++) {
            char line[GRID_COLS];
            if (system_rows[i].action == SYSTEM_BOOT)
                snprintf(line, sizeof line, "   %-14s%s", system_rows[i].label,
                         bootscreen_is_redux() ? "Redux" : "Stock");
            else
                snprintf(line, sizeof line, "   %s", system_rows[i].label);
            body(i, line);
            if (i == selected) grid_invert(ROW_BODY0 + i, 1, GRID_COLS - 2);
        }
        break;
    case SCREEN_PACKAGES: {
        frame("Settings > System > Packages", "A:Install  X:Remove  B:Back  M:Menu", 1, 0);
        int n = pkgs_count(), win = n < list_window() ? n : list_window();
        char line[GRID_COLS];
        for (int i = 0; i < win; i++) {
            int idx = scroll + i;
            snprintf(line, sizeof line, "   %-10.10s %-13s %.56s", pkgs_name(idx),
                     pkgs_installed(idx) ? "Installed" : "-", pkgs_desc(idx));
            body(i, line);
            if (idx == selected) grid_invert(ROW_BODY0 + i, 1, GRID_COLS - 2);
        }
        body(win + 1, "  Ubuntu packages from Redux's list, over Wi-Fi. Never upgrades what is installed;");
        body(win + 2, "  refuses anything that would change other packages. Log: packages.log");
        break;
    }
    case SCREEN_PKG_CONFIRM: {
        frame(pkg_remove ? "Remove package" : "Install package",
              stock_started ? "B:Back" : (pkg_remove ? "Hold A 3s:Remove  B:Cancel" : "Hold A 3s:Install  B:Cancel"), 1, 0);
        char line[GRID_COLS];
        snprintf(line, sizeof line, "  %s  %s", pkgs_name(pkg_index), pkgs_desc(pkg_index));
        body(0, line);
        body(2, pkg_remove ? "  apt-get remove, only if nothing else would be removed."
                           : "  apt-get update, then install. Refused if any installed package would change.");
        body(3, "  Hold A for 3 seconds. Release, or any other button, cancels.");
        draw_hold_bar(5, HOLD_DESTRUCT_MS);
        if (stock_msg[0]) { snprintf(line, sizeof line, "  %s", stock_msg); body(7, line); }
        break;
    }
    case SCREEN_SYSINFO: {
        frame("System Tools", "B:Back", 1, 0);
        sysinfo_row_t rows[SYSINFO_MAX_ROWS];
        int n = sysinfo_collect(rows, SYSINFO_MAX_ROWS);
        for (int i = 0; i < n && i < BODY_ROWS; i++) {
            char line[GRID_COLS];
            snprintf(line, sizeof line, "  %-14.14s %.40s", rows[i].label, rows[i].value);
            body(i, line);
        }
        break;
    }
    case SCREEN_RESET_CONFIRM:
        frame("Reset All", stock_started ? "B:Back" : "Hold A 3s:Reset  B:Cancel", 1, 0);
        body(0, "  Puts Redux's own settings back to defaults: colours, brightness, screen");
        body(1, "  timeout, font and the saved volume.");
        body(2, "  Never touches games, saves, BIOS, Wi-Fi networks, the boot screen or stock settings.");
        if (!stock_started) body(4, "  Hold A for 3 seconds. Release, or any other button, cancels.");
        draw_hold_bar(6, HOLD_DESTRUCT_MS);
        if (stock_msg[0]) {
            char line[GRID_COLS];
            snprintf(line, sizeof line, "  %s", stock_msg);
            body(8, line);
        }
        break;
    case SCREEN_UPDATE_CONFIRM: {
        frame(upd_rollback ? "Roll back" : "Install update",
              stock_started ? "B:Back" : "Hold A 3s:Install and reboot  B:Cancel", 1, 0);
        char line[GRID_COLS];
        if (upd_rollback) snprintf(line, sizeof line, "  Roll back to:   %s   (reached the menu before; kept here)", upd_sha);
        else snprintf(line, sizeof line, "  New build:      %s   (downloaded, checksum OK)", upd_sha);
        body(0, line);
        snprintf(line, sizeof line, "  Running build:  %s   (kept for roll-back)", REDUX_BUILD); body(1, line);
        body(3, "  Installs it as dmenu.bin.new, then renames it, then reboots.");
        body(4, "  Hold A for 3 seconds. Release, or any other button, cancels.");
        draw_hold_bar(6, HOLD_DESTRUCT_MS);
        if (stock_msg[0]) { snprintf(line, sizeof line, "  %s", stock_msg); body(8, line); }
        break;
    }
    case SCREEN_RESTART_CONFIRM:
        frame("Restart", "Hold A 3s:Restart  B:Cancel", 1, 0);
        body(0, "  Runs sync, then reboot.");
        body(2, "  Hold A for 3 seconds. Release, or any other button, cancels.");
        draw_hold_bar(4, HOLD_DESTRUCT_MS);
        if (stock_msg[0]) {
            char line[GRID_COLS];
            snprintf(line, sizeof line, "  %s", stock_msg);
            body(6, line);
        }
        break;
    case SCREEN_POWEROFF_CONFIRM:
        frame("Power Off", "Hold A 3s:Power Off  B:Cancel", 1, 0);
        body(0, "  Runs sync, then poweroff.");
        body(2, "  Hold A for 3 seconds. Release, or any other button, cancels.");
        draw_hold_bar(4, HOLD_DESTRUCT_MS);
        if (stock_msg[0]) {
            char line[GRID_COLS];
            snprintf(line, sizeof line, "  %s", stock_msg);
            body(6, line);
        }
        break;
    case SCREEN_BOOT_CONFIRM: {
        int to_stock = bootscreen_is_redux();
        frame("Boot Screen", stock_started ? "B:Back"
              : to_stock ? "Hold A 3s:Restore stock  B:Back" : "Hold A 3s:Install Redux  B:Back", 1, 0);
        if (stock_started) {
            body(0, to_stock ? "  Boot screen: Redux" : "  Boot screen: Stock");
        } else if (to_stock) {
            body(0, "  Puts the saved stock boot screen back on the boot partition.");
            body(1, "  The saved copy is kept.");
        } else {
            body(0, "  Replaces the picture shown at power-on with the Redux one.");
            body(1, "  The stock picture is saved first and can be restored here.");
        }
        body(2, "  Writes to the boot partition. Keep the handheld on until it says Done.");
        if (!stock_started) body(4, "  Hold A for 3 seconds. Release, or any other button, cancels.");
        draw_hold_bar(6, HOLD_DESTRUCT_MS);
        if (stock_msg[0]) {
            char line[GRID_COLS];
            snprintf(line, sizeof line, "  %s", stock_msg);
            body(8, line);
        }
        break;
    }
    case SCREEN_STOCK_CONFIRM:
        frame("Stock Menu", "Hold A 3s:Restore  B:Cancel", 1, 0);
        body(0, "  Restores the stock launcher from dmenu_ln.bak.");
        body(1, "  Copies it to dmenu_ln.new, then renames that");
        body(2, "  over /mnt/vendor/ctrl/dmenu_ln, syncs, and reboots.");
        body(3, "  The backup file is kept. Refuses if it is missing.");
        body(5, "  Hold A for 3 seconds. Release, or any other button, cancels.");
        draw_hold_bar(7, HOLD_DESTRUCT_MS);
        if (stock_msg[0]) {
            char line[GRID_COLS];
            snprintf(line, sizeof line, "  %s", stock_msg);
            body(9, line);
        }
        break;
    case SCREEN_WIFI_KEY: {
        frame("Wi-Fi password", "A:Type  B:Back  Start:Connect", 1, 0);
        const wifi_ap_t *ap = wifi_ap(wifi_pick);
        char line[GRID_COLS];
        snprintf(line, sizeof line, "  Network: %.48s", ap ? ap->ssid : "");
        body(0, line);
        char stars[64];
        int ns = wifi_pass_len > 63 ? 63 : wifi_pass_len;
        for (int i = 0; i < ns; i++) stars[i] = '*';
        stars[ns] = '\0';
        snprintf(line, sizeof line, "  Password: %s", stars);
        body(1, line);
        snprintf(line, sizeof line, "  Shift: %s   Sym: %s",
                 key_shift ? "on" : "off", key_sym ? "on" : "off");
        body(2, line);
        {
            int nrows = kb_char_rows();
            for (int r = 0; r < nrows; r++) {
                const char *src = key_sym ? sym_rows[r] : kb_rows[r];
                char row[GRID_COLS];
                int p = 0;
                row[p++] = ' ';
                row[p++] = ' ';
                int mark = -1;
                for (int c = 0; src[c] && p + 2 < GRID_COLS; c++) {
                    char ch = src[c];
                    if (!key_sym && key_shift && ch >= 'a' && ch <= 'z')
                        ch = (char)(ch - 'a' + 'A');
                    if (key_row == r && key_col == c) mark = p;
                    row[p++] = ch;
                    row[p++] = ' ';
                }
                row[p] = '\0';
                body(4 + r, row);
                if (mark >= 0) {
                    int cell = 1 + mark;
                    grid_invert(ROW_BODY0 + 4 + r, cell, cell);
                }
            }
            char row[GRID_COLS];
            int p = 0;
            int start_at[KB_ACTS], end_at[KB_ACTS];
            row[p++] = ' ';
            row[p++] = ' ';
            for (int a = 0; a < KB_ACTS; a++) {
                if (a && p + 1 < GRID_COLS) row[p++] = ' ';
                start_at[a] = p;
                for (const char *s = kb_acts[a]; *s && p + 1 < GRID_COLS; s++) row[p++] = *s;
                end_at[a] = p - 1;
            }
            row[p] = '\0';
            body(4 + nrows, row);
            if (key_row == nrows) {
                int c0 = 1 + start_at[key_col];
                int c1 = 1 + end_at[key_col];
                grid_invert(ROW_BODY0 + 4 + nrows, c0, c1);
            }
        }
        break;
    }
    }
    dirty = 0;
}
