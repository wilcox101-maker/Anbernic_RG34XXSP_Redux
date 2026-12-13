/* RG34XXSP Redux frontend.
 *
 *   rg34xxsp-redux                     run in a 720x480 window
 *   rg34xxsp-redux --accent RRGGBB     choose the accent colour (default 00FFFF, BIOS cyan)
 *   rg34xxsp-redux --version           print the build id and exit
 *   rg34xxsp-redux --dump              print the five F0 screens as text and exit (tests)
 *
 * Redraws only when something changes (input, the hold-A timer, the clock),
 * so an idle menu costs almost nothing on battery.
 * On device, a successful launch sets ui_should_exit(); main exits so loadapp.sh runs /tmp/.next.
 * Stock builds read /dev/input/event1 and event0 directly. */
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "apps.h"
#include "grid.h"
#include "platform.h"
#include "remap.h"
#include "screentimeout.h"
#include "brightness.h"
#include "govrestore.h"
#include "engprofile.h"
#include "lidwatch.h"
#include "term.h"
#include "btchip.h"
#include "oskd.h"
#include "heatguard.h"
#include "buildhist.h"
#include "ui.h"
#if defined(REDUX_PLATFORM_STOCK) || defined(REDUX_PLATFORM_MAINLINE)
#include "evdev_reader.h"   /* mainline: evdev_mainline.c implements it (H700 R21 I1-I6) */
#include "launcher.h"
#include "systems.h"
#include <unistd.h>
#endif

#define VIDEO_RETRY_MS 30000u      /* keep trying to open the display this long at boot */
#define VIDEO_RETRY_STEP_MS 500u
#define BOOT_REPAINT_MS 15000u   /* repaint about once a second for this long after start */
#define SCREEN_W (GRID_COLS * FONT_W)
#define SCREEN_H (GRID_ROWS * FONT_H)

static void print_build_id(FILE *out) {
    fprintf(out, REDUX_ID_FMT "\n", REDUX_BUILD);
}

/* run.sh already sends stderr to redux.log, so this is the only write. */
static void log_build_id(void) {
    print_build_id(stderr);
}

static int parse_hex_color(const char *s, Uint8 *r, Uint8 *g, Uint8 *b) {
    if (!s || strlen(s) != 6) return -1;
    char *end;
    unsigned long v = strtoul(s, &end, 16);
    if (*end) return -1;
    *r = (Uint8)(v >> 16); *g = (Uint8)(v >> 8); *b = (Uint8)v;
    return 0;
}

/* Print each F0 mock-up screen as text, with the clock fixed to the spec's 12:34. */
static int dump_screens(void) {
    static const struct { screen_t s; const char *name; } shots[] = {
        { SCREEN_MAIN, "main" }, { SCREEN_ROMS, "roms" }, { SCREEN_SETTINGS, "settings" },
        { SCREEN_ENG, "eng-cpu" }, { SCREEN_ENG, "eng-battery" }, { SCREEN_INTERNET, "internet" },
    };
    static char buf[GRID_ROWS * (GRID_COLS * 3 + 1) + 1];
    platform_set_fixed_clock("12:34");
    for (size_t i = 0; i < sizeof shots / sizeof shots[0]; i++) {
        ui_show(shots[i].s);
        if (shots[i].s == SCREEN_ENG)
            ui_set_eng_tab(strcmp(shots[i].name, "eng-battery") == 0 ? ENG_BATTERY : ENG_CPU);
        ui_draw();
        grid_dump(buf, sizeof buf);
        printf("=== %s ===\n%s", shots[i].name, buf);
    }
    ui_busy_full("Loading ROM",
            "Game    Super Mario World\n"
            "System  SNES\n"
            "Engine  RetroArch / snes9x\n"
            "Card    TF1\n"
            "\n"
            "Starting emulator, please wait...\n"
            "Tip: press MENU in-game to open the RetroArch menu");
    grid_dump(buf, sizeof buf);
    printf("=== loading ===\n%s", buf);
    return 0;
}

/* --shots DIR: draw review screens into DIR/<name>.bmp at the panel's size, with no window and no
   display (SDL software renderer on a plain surface), so a PC or CI can show what the device would.
   On mainline the systems come from redux-run --list (REDUX_RUN_LIST overrides the command) and the
   games from REDUX_ROMS, so the shots show a real launch-contract table. Clock fixed at 12:34. */
static int save_shots(const char *dir) {
    static const struct { screen_t s; const char *name; } shots[] = {
        { SCREEN_MAIN, "main" }, { SCREEN_SYSTEMS, "systems" }, { SCREEN_ROMS, "roms" },
        { SCREEN_SETTINGS, "settings" }, { SCREEN_APPS, "apps" }, { SCREEN_SYSINFO, "sysinfo" },
        { SCREEN_ENG, "eng-cpu" },
    };
    SDL_Surface *surf = SDL_CreateRGBSurfaceWithFormat(0, GRID_COLS * FONT_W, GRID_ROWS * FONT_H, 32,
                                                       SDL_PIXELFORMAT_ARGB8888);
    SDL_Renderer *ren = surf ? SDL_CreateSoftwareRenderer(surf) : NULL;
    if (!ren) { fprintf(stderr, "--shots: %s\n", SDL_GetError()); return 1; }
    platform_set_fixed_clock("12:34");
#ifdef REDUX_PLATFORM_MAINLINE
    if (systems_contract_init(getenv("REDUX_RUN_LIST")) < 0)
        fprintf(stderr, "--shots: redux-run --list failed; no systems\n");
    /* App Center: the card apps come from REDUX_ROMS/APPS, as they would from /roms/APPS on a card. */
    static char card_apps[512];
    const char *roms = getenv("REDUX_ROMS");
    if (roms && roms[0] && !strchr(roms, ':')) {
        snprintf(card_apps, sizeof card_apps, "%s/APPS", roms);
        apps_set_card_dir(card_apps, 2);
    }
#endif
    ui_init();
    int rc = 0;
    char path[512];
    for (size_t i = 0; i < sizeof shots / sizeof shots[0]; i++) {
        ui_show(shots[i].s);
        if (shots[i].s == SCREEN_ENG) ui_set_eng_tab(ENG_CPU);
        ui_draw();
        grid_present(ren);
        SDL_RenderPresent(ren);
        snprintf(path, sizeof path, "%s/%s.bmp", dir, shots[i].name);
        if (SDL_SaveBMP(surf, path) != 0) { fprintf(stderr, "--shots: %s: %s\n", path, SDL_GetError()); rc = 1; }
        else printf("%s\n", path);
    }
    SDL_DestroyRenderer(ren);
    SDL_FreeSurface(surf);
    return rc;
}

#if defined(REDUX_PLATFORM_STOCK) || defined(REDUX_PLATFORM_MAINLINE)
static uint32_t last_input_ms;   /* screen timeout: last button press or release */

static void on_device_button(logical_button_t btn, int pressed) {
    last_input_ms = SDL_GetTicks();
    brightness_dim(0);               /* any button undims; the press still counts */
    ui_button(btn, pressed, SDL_GetTicks());
}
#endif

static SDL_Renderer *g_ren;

static void present_frame(void) {
    if (!g_ren) return;
    grid_present(g_ren);
    SDL_RenderPresent(g_ren);
}

int main(int argc, char **argv) {
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--dump")) { grid_set_skin(GRID_SKIN_CLASSIC); ui_init(); return dump_screens(); }
        if (!strcmp(argv[i], "--shots") && i + 1 < argc) return save_shots(argv[i + 1]);
        if (!strcmp(argv[i], "--version")) { print_build_id(stdout); return 0; }
        if (!strcmp(argv[i], "--accent") && i + 1 < argc) {
            Uint8 r, g, b;
            if (parse_hex_color(argv[++i], &r, &g, &b) != 0) {
                fprintf(stderr, "--accent wants RRGGBB, e.g. FFB000 for amber\n");
                return 2;
            }
            grid_set_accent(r, g, b);
            continue;
        }
        fprintf(stderr, "usage: %s [--accent RRGGBB] [--dump] [--shots DIR] [--version]\n", argv[0]);
        return 2;
    }

    log_build_id();
#ifdef REDUX_PLATFORM_STOCK
    /* First start of a boot: apply the saved Engineering profile, unless two starts in a row
       never reached the menu (F5 step 2). Before govrestore, so its baseline is the profile. */
    engprofile_at_start();
    /* First thing back from a game or app: put the CPU governor back (F4 step 2). */
    govrestore_at_start();
    fflush(stdout);
#endif

    /* At boot the Mali kernel driver can still be loading when we start: SDL then fails with
       "Could not initialize EGL" (device log, 2026-11-10, start at 10.7 s). Exiting costs a 30 s
       black wait in dmenu_ln, so retry here for up to VIDEO_RETRY_MS instead. */
    SDL_Window *win = NULL;
    SDL_Renderer *ren = NULL;
    for (uint32_t waited = 0;; waited += VIDEO_RETRY_STEP_MS) {
        if (SDL_Init(SDL_INIT_VIDEO) == 0) {
            win = SDL_CreateWindow("RG34XXSP Redux", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                   SCREEN_W, SCREEN_H, SDL_WINDOW_SHOWN);
#ifdef REDUX_PLATFORM_MAINLINE
            /* R21 D2: KMSDRM honours vsync through page flips; stock's SDL ignored the flag. */
            ren = win ? SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC) : NULL;
#else
            ren = win ? SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED) : NULL;
#endif
            if (!ren) ren = win ? SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE) : NULL;
            if (ren) {
                g_ren = ren;
                if (waited) fprintf(stderr, "video ready after %u ms of retries\n", (unsigned)waited);
                break;
            }
            if (win) SDL_DestroyWindow(win);
            win = NULL;
        }
        if (waited == 0 || waited + VIDEO_RETRY_STEP_MS >= VIDEO_RETRY_MS)
            fprintf(stderr, "SDL video not ready (%u ms): %s\n", (unsigned)waited, SDL_GetError());
        SDL_Quit();
        if (waited + VIDEO_RETRY_STEP_MS >= VIDEO_RETRY_MS) return 1;
        SDL_Delay(VIDEO_RETRY_STEP_MS);
    }

#ifdef REDUX_PLATFORM_STOCK
    launcher_clear_next();
    if (lidwatch_install() == 0) launcher_set_lidwatch(lidwatch_path());   /* F4 step 4 */
    else fprintf(stderr, "warning: could not write %s; no save flush on lid close\n", lidwatch_path());
    /* Bluetooth chip: stock's menu runs setBluetooth.sh init at boot; Redux does the same (the owner A). */
    if (btchip_at_start()) fprintf(stderr, "bluetooth: setBluetooth.sh init started\n");
    /* Global on-screen keyboard (the owner 2026-11-18): only when Settings > On-screen Keyboard is On. */
    if (oskd_at_start() < 0) fprintf(stderr, "warning: on-screen keyboard not started (%s)\n", oskd_path());
    /* Redux Terminal: Apps lists it only while this copy exists (apps_launch checks the path). */
    if (term_install() != 0) fprintf(stderr, "warning: could not write %s\n", term_path());
    /* F5 step 4: the heat guard. A copy already running (started earlier this boot) keeps going. */
    if (heatguard_install() != 0 || heatguard_start() != 0)
        fprintf(stderr, "warning: heat guard not started (%s)\n", heatguard_path());
    if (evdev_open() != 0)
        fprintf(stderr, "warning: could not open /dev/input/event1\n");
#elif defined(REDUX_PLATFORM_MAINLINE)
    /* ReduxOS launch contract: the systems ReduxOS can run, and where a launch request goes. */
    {
        static char req[256];
        const char *rt = getenv("XDG_RUNTIME_DIR");
        if (rt && rt[0]) snprintf(req, sizeof req, "%s/redux-menu.request", rt);
        else snprintf(req, sizeof req, "/tmp/redux-menu-%u.request", (unsigned)getuid());
        launcher_set_next_path(req);
        launcher_clear_next();
        int n = systems_contract_init(getenv("REDUX_RUN_LIST"));
        if (n < 0) fprintf(stderr, "warning: redux-run --list failed; no systems offered\n");
    }
    if (evdev_open() != 0)
        fprintf(stderr, "warning: no gpio-keys-gamepad input device\n");
#endif

    ui_set_present(present_frame);
    ui_init();
#ifdef REDUX_PLATFORM_MAINLINE
    ui_set_os_hotkeys(1);   /* ReduxOS: triggerhappy owns Vol and Menu+Vol (brightness) */
#endif
    const uint32_t start_ms = SDL_GetTicks();
    int running = 1;
    while (running && !ui_should_exit()) {
        /* For the first seconds after start, repaint even when nothing changed: at boot the
           first frames can land before the display shows them, and the stock boot logo stayed
           up until the next change (~45 s on the device, 2026-11-10). */
        if (ui_dirty() || SDL_GetTicks() - start_ms < BOOT_REPAINT_MS) {
            ui_draw();
            /* Draw the same frame into every buffer the display backend flips between. On the
               device (Anbernic SDL 2.0.12, page-flipped framebuffer) presenting once left the
               previous frame in the other buffer, so two highlights showed (the owner, 2026-11-10). */
            for (int i = 0; i < PRESENT_BUFFERS; i++) present_frame();
#ifdef REDUX_PLATFORM_STOCK
            static int menu_seen;
            if (!menu_seen && ui_screen() == SCREEN_MAIN) {
                engprofile_menu_reached();
                buildhist_menu_reached(REDUX_BUILD, time(NULL));   /* Engineering > Update: this build works */
                menu_seen = 1;
            }
#endif
        }
        SDL_Event e;
        int have_event;
#if defined(REDUX_PLATFORM_STOCK) || defined(REDUX_PLATFORM_MAINLINE)
        /* Sleep on the input devices, not on SDL: SDL never sees event0/event1, so waiting in
           SDL_WaitEventTimeout would delay every button press by up to ui_wait_ms() (1 s idle). */
        evdev_wait((int)ui_wait_ms());
        evdev_poll(on_device_button);
        /* Lid closed or screen timeout: the stock lid/timeout path (pwr_new.sh auto). */
        if (!brightness_dimmed() && SDL_GetTicks() - last_input_ms >= BRIGHTNESS_DIM_AFTER_MS)
            brightness_dim(1);               /* idle in the menu: 30 % backlight */
        if (evdev_lid_closed() || screentimeout_due(SDL_GetTicks() - last_input_ms)) {
            evdev_auto_sleep();               /* returns after wake (or never, on shutdown) */
            last_input_ms = SDL_GetTicks();
            brightness_dim(0);
            for (int i = 0; i < PRESENT_BUFFERS; i++) present_frame();   /* repaint after resume */
        }
        have_event = SDL_PollEvent(&e);
#else
        have_event = SDL_WaitEventTimeout(&e, (int)ui_wait_ms());
#endif
        if (have_event) {
            do {
                if (e.type == SDL_QUIT) running = 0;
                if ((e.type == SDL_KEYDOWN && !e.key.repeat) || e.type == SDL_KEYUP) {
                    logical_button_t btn = remap_key(e.key.keysym.sym);
                    if (btn != LB_NONE) ui_button(btn, e.type == SDL_KEYDOWN, SDL_GetTicks());
                }
                if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_EXPOSED) {
                    grid_present(ren);   /* window uncovered: repaint the last frame */
                    SDL_RenderPresent(ren);
                }
            } while (SDL_PollEvent(&e));
        }
        ui_tick(SDL_GetTicks());
    }

#if defined(REDUX_PLATFORM_STOCK) || defined(REDUX_PLATFORM_MAINLINE)
    evdev_close();
#endif
    /* A launch already presented the wait screen. Do not clear or present
       again, and do not tear SDL down: that blanks the framebuffer before
       the emulator takes it. Whether the image survives the handover is
       still a device check. */
    if (!ui_should_exit()) {
        SDL_DestroyRenderer(ren);
        SDL_DestroyWindow(win);
        SDL_Quit();
    }
    return 0;   /* on a launch, loadapp.sh now runs /tmp/.next */
}
