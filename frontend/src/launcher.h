#ifndef REDUX_LAUNCHER_H
#define REDUX_LAUNCHER_H

/* F2 launcher: write /tmp/.next and return. main() exits so loadapp.sh runs it.
   Never formats a partition. Paths only. */

typedef enum {
    LAUNCH_RETROARCH,
    LAUNCH_PPSSPP,
    LAUNCH_DRASTIC,
    LAUNCH_DGE,      /* standalone .dge: core = binary path, rom optional */
    LAUNCH_PCSX,
    LAUNCH_PORTMASTER,
    LAUNCH_SCRIPT,   /* a .sh from the card's Roms/PORTS: core = script path */
    LAUNCH_OPENBOR,  /* as stock dmenu.bin: openbor.sh "<pak>" (seeds cfg/controls), then
                        cd deep/openBOR && ./OpenBOR.dge "<pak>" (decision 2026-11-14, option A) */
    LAUNCH_REDUX_RUN, /* ReduxOS launch contract: core = system id (systems.tsv folder); the request
                        line is "SYSTEM<TAB>PATH" and the session runs `redux-run SYSTEM PATH` */
    LAUNCH_COUNT
} launch_target_t;

/* Set the path written instead of /tmp/.next (for desktop tests). */
void launcher_set_next_path(const char *path);

/* Delete the launch file at start, so an old launch line never runs again. */
void launcher_clear_next(void);

/* Write the launch line and return 0 on success, -1 on error.
   core is used only for LAUNCH_RETROARCH (e.g. "gpsp_libretro.so").
   Does not call exit(). */
int launcher_start(launch_target_t target, const char *core, const char *rom_path);

/* A program on internal storage, run from its own folder: cd '<dir>' && <env> ./'<name>' <args>.
   env and args are fixed strings from Redux's own tables, written as given (not quoted);
   either may be NULL. Returns 0 or -1, like launcher_start. */
int launcher_start_app(const char *bin, const char *env, const char *args);

/* The stock video player (vp.dge) plays a file by writing a new /tmp/.next (./FFplay.sh "<file>"),
   setting /tmp/vpRun.ini and exiting; stock dmenu_ln then runs vp.dge again in its menu slot.
   Run from Redux's own .next, nobody would run that new .next. So this writes a loop:
   exec bash (so the shell stops reading the .next file it is about to be overwritten),
   run the player, and while it leaves an FFplay.sh line, play it and start the player again.
   On quit, clear /tmp/vpRun.ini so dmenu_ln comes back to Redux. bin: absolute path of the
   player, from Redux's own table; refused if it contains a quote. Returns 0 or -1. */
int launcher_start_video(const char *bin);

/* Prefix the next .dge or app launch line with `env` (e.g. "LD_PRELOAD=/tmp/redux-vsync.so").
   Used once, then cleared. NULL or "" clears it. */
void launcher_set_preload(const char *env);

/* Path of redux-lidwatch, run beside every RetroArch launch; NULL or "" = none (F4 step 4). */
void launcher_set_lidwatch(const char *path);

#endif
