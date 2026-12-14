#ifndef REDUX_UI_H
#define REDUX_UI_H

#include <stdint.h>
#include "remap.h"

/* Git short SHA from CMake, or "dev" when git is not available. */
#ifndef REDUX_BUILD
#define REDUX_BUILD "dev"
#endif
#define REDUX_ID_FMT "v0.1-dev - %s"

typedef enum {
    SCREEN_MAIN, SCREEN_ROMS, SCREEN_SETTINGS, SCREEN_ENG_CONFIRM,
    SCREEN_ENG, SCREEN_INTERNET, SCREEN_SYSTEMS, SCREEN_WIFI, SCREEN_WIFI_KEY,
    SCREEN_WIFI_RESULT, SCREEN_SYSTEM_DEFAULTS, SCREEN_STOCK_CONFIRM, SCREEN_SYSINFO,
    SCREEN_UI_COLORS, SCREEN_RESTART_CONFIRM, SCREEN_POWEROFF_CONFIRM,
    SCREEN_APPS, SCREEN_BOOT_CONFIRM, SCREEN_RESET_CONFIRM, SCREEN_CARDS, SCREEN_UPDATE_CONFIRM, SCREEN_UI, SCREEN_AUDIO, SCREEN_PACKAGES, SCREEN_PKG_CONFIRM,
    SCREEN_FAVS, SCREEN_DEVICE
} screen_t;

/* Engineering tabs. Only CPU and Battery have content now. */
typedef enum {
    ENG_CPU = 0, ENG_GPU, ENG_BATTERY, ENG_THERMAL, ENG_DISPLAY, ENG_INPUT, ENG_STORAGE, ENG_LOGS, ENG_SYSTEM,
    ENG_UPDATE,
    ENG_TAB_COUNT
} eng_tab_t;

/* Resume file written just before /tmp/.next. On tmpfs, so a reboot clears it. */
#define UI_RESUME_PATH "/tmp/redux.state"

/* Present a frame this many times so every page-flipped buffer gets it. */
#define PRESENT_BUFFERS 3

void ui_init(void);

/* For tests: choose the Engineering tab; read the current screen and tab. */
void ui_set_eng_tab(eng_tab_t t);
screen_t ui_screen(void);
eng_tab_t ui_eng_tab(void);

/* A logical button went down (pressed = 1) or up (pressed = 0) at time now_ms. */
void ui_button(logical_button_t btn, int pressed, uint32_t now_ms);
/* ReduxOS: the OS handles Vol and Menu+Vol (brightness); the menu only shows the level, and M acts
   on a plain tap (released with no other button in between). Off by default (stock, desktop). */
void ui_set_os_hotkeys(int on);

/* Advance timers (the hold-A confirm). Call when a wait times out. */
void ui_tick(uint32_t now_ms);

/* 1 if something changed since the last ui_draw(). */
int ui_dirty(void);

/* How long main may sleep before the next ui_tick() is needed (ms). */
uint32_t ui_wait_ms(void);

/* Fill the grid for the current screen. grid_present() then puts it on screen. */
void ui_draw(void);

/* For tests: jump straight to a screen. */
void ui_show(screen_t s);

/* 1 if a launch was requested and main should exit so loadapp.sh runs /tmp/.next. */
int ui_should_exit(void);

/* Draw a BIOS-style wait window and present it PRESENT_BUFFERS times.
   detail may be several lines separated by '\n'. No progress bar. */
void ui_set_present(void (*present_one)(void));
void ui_busy(const char *title, const char *detail);
/* The same window filling the whole screen: game and app launches (the owner 2026-11-17). */
void ui_busy_full(const char *title, const char *detail);
const char *ui_last_busy(void);

/* For tests: the highlighted row, and how far a long list has scrolled. */
int ui_list_selected(void);
int ui_list_scroll(void);
int ui_list_window(void);   /* rows a scrolling list shows at the current text sizes */

#endif
