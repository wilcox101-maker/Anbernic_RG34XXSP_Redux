#include "launcher.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *next_path = "/tmp/.next";
/* run.sh's log on appfs (never the Roms card). */
#define REDUX_LOG "/mnt/vendor/redux/redux.log"

/* One-shot environment prefix for the next .dge or app launch (vsync preload). */
static char preload[300];
void launcher_set_preload(const char *env) {
    snprintf(preload, sizeof preload, "%s", env ? env : "");
}


/* F4 step 4: redux-lidwatch path, run beside every RetroArch game (empty = none). */
static char lidwatch[200];
void launcher_set_lidwatch(const char *path) {
    snprintf(lidwatch, sizeof lidwatch, "%s", path ? path : "");
}

void launcher_set_next_path(const char *path) {
    next_path = path;
}

/* dmenu_ln runs /tmp/.next after every exit 0 and never deletes it, so a launch line left from
   an earlier game or app would run again after a clean exit with no choice (#185 check 25).
   Called once at start: by then dmenu_ln has already run it. */
void launcher_clear_next(void) {
    remove(next_path);
}

/* Quote a path for a shell single-quoted string: 'foo'bar' -> 'foo'\''bar' */
static void quote(FILE *f, const char *s) {
    fputc('\'', f);
    for (; *s; s++) {
        if (*s == '\'') {
            fputs("'\\''", f);
        } else {
            fputc(*s, f);
        }
    }
    fputc('\'', f);
}

/* ELF emulators: stock dmenu.bin runs them as ./NAME from their own folder
   (PPSSPP needs ./assets), so we cd there first. */
static const char *elf_dir_for(launch_target_t t) {
    switch (t) {
    case LAUNCH_PPSSPP: return "/mnt/vendor/deep/ppsspp";
    case LAUNCH_PCSX:   return "/mnt/vendor/bin/game/pcsx_rearmed";
    default:            return NULL;
    }
}

static const char *script_for(launch_target_t t) {
    switch (t) {
    case LAUNCH_RETROARCH:  return "/mnt/mod/ctrl/RA_launch.sh";
    case LAUNCH_PPSSPP:     return "/mnt/vendor/deep/ppsspp/PPSSPPSDL";
    case LAUNCH_DRASTIC:    return "/mnt/vendor/deep/drastic-modify/launch.sh";
    case LAUNCH_PCSX:       return "/mnt/vendor/bin/game/pcsx_rearmed/pcsx";
    case LAUNCH_PORTMASTER: return "/roms/ports/PortMaster/PortMaster.sh";
    /* Stock dmenu.bin runs OpenBOR .pak games through this appfs script (strings, 2026-11-13). */
    case LAUNCH_OPENBOR:    return "/mnt/vendor/deep/openBOR/scripts/openbor.sh";
    default:                return NULL;
    }
}

int launcher_start_app(const char *bin, const char *env, const char *args) {
    const char *slash = bin ? strrchr(bin, '/') : NULL;
    if (!slash || slash == bin || !slash[1]) return -1;
    char dir[512];
    size_t n = (size_t)(slash - bin);
    if (n >= sizeof dir) return -1;
    memcpy(dir, bin, n);
    dir[n] = '\0';
    FILE *f = fopen(next_path, "w");
    if (!f) return -1;
    fprintf(f, "cd ");
    quote(f, dir);
    fprintf(f, " && ");
    if (preload[0]) fprintf(f, "%s ", preload);
    preload[0] = '\0';
    if (env && env[0]) fprintf(f, "%s ", env);
    fprintf(f, "./");
    quote(f, slash + 1);
    if (args && args[0]) fprintf(f, " %s", args);
    fputc('\n', f);
    fclose(f);
    return 0;
}

int launcher_start_video(const char *bin) {
    const char *slash = bin ? strrchr(bin, '/') : NULL;
    if (!slash || slash == bin || !slash[1] || bin[0] != '/' || strpbrk(bin, "'\"\\$`")) return -1;
    FILE *f = fopen(next_path, "w");
    if (!f) return -1;
    fprintf(f, "cd ");
    fwrite(bin, 1, (size_t)(slash - bin), f);
    /* Diagnostics (queue 12a, 2026-11-13: two fixes failed on the device with no log): each
       step's exit code, what the player left in /tmp/.next, and the last output of the player
       and of the playback go to redux.log. Output is kept in /tmp (RAM) and only its tail is
       logged. No single quote may appear inside this bash -c string. */
    fprintf(f, " && exec /bin/bash -c '"
               "L=" REDUX_LOG "; T=/tmp/redux-vp.out; "
               "while :; do rm -f /tmp/.next; AUDIODEV=hw:2,0 ./%s >$T 2>&1; rc=$?; "
               "{ echo \"[video] player exit=$rc next=$(head -c 300 /tmp/.next 2>/dev/null) ini=$(head -c 200 /tmp/vpRun.ini 2>/dev/null)\"; "
               "tail -c 600 $T; echo; } >>$L 2>/dev/null; "
               "grep -q FFplay.sh /tmp/.next 2>/dev/null || break; "
               "mv -f /tmp/.next /tmp/.vpnext; sh /tmp/.vpnext >$T 2>&1; rc=$?; "
               "{ echo \"[video] playback exit=$rc\"; tail -c 600 $T; echo; } >>$L 2>/dev/null; done; "
               "rm -f /tmp/vpRun.ini /tmp/.vpnext /tmp/.next $T'\n", slash + 1);
    fclose(f);
    return 0;
}

/* ReduxOS (docs/launch-contract.md in the ReduxOS repo): one request line, no shell. A tab or a newline
   in either field would change its meaning, so both are refused. */
static int start_redux_run(const char *sys, const char *path) {
    if (!sys || !sys[0] || !path || !path[0]) return -1;
    if (strpbrk(sys, "\t\n/") || strpbrk(path, "\t\n")) return -1;
    FILE *f = fopen(next_path, "w");
    if (!f) return -1;
    fprintf(f, "%s\t%s\n", sys, path);
    return fclose(f) == 0 ? 0 : -1;
}

int launcher_start(launch_target_t target, const char *core, const char *rom_path) {
    if (target == LAUNCH_REDUX_RUN) return start_redux_run(core, rom_path);
    if (target == LAUNCH_OPENBOR && (!rom_path || !rom_path[0])) return -1;   /* the engine needs a pak */
    FILE *f = fopen(next_path, "w");
    if (!f) return -1;

    /* dmenu.bin prefixes launches with AUDIODEV=hw:2,0.
       A shell variable prefix applies only to the command right after it,
       so for ELF targets it goes after the cd, directly in front of the emulator. */
    const char *audiodev = "AUDIODEV=hw:2,0 ";

    if (target == LAUNCH_SCRIPT) {
        /* Same as stock dmenu.bin for PORTS: from the script's own folder, with bash. */
        const char *slash = core ? strrchr(core, '/') : NULL;
        if (!slash || slash == core || !slash[1]) { fclose(f); return -1; }
        char dir[512];
        size_t n = (size_t)(slash - core);
        if (n >= sizeof dir) { fclose(f); return -1; }
        memcpy(dir, core, n);
        dir[n] = '\0';
        fprintf(f, "cd ");
        quote(f, dir);
        fprintf(f, " && %s/bin/bash ./", audiodev);
        quote(f, slash + 1);
        fputc('\n', f);
    } else if (target == LAUNCH_DGE) {
        /* core is the .dge binary path. Stock dmenu.bin runs a .dge as
           cd "<dir>" && ./<name>.dge (strings, 2026-11-13), and the .dge files load
           their resources relative to that folder, so do the same. */
        if (!core) { fclose(f); return -1; }
        const char *slash = strrchr(core, '/');
        if (!slash || slash == core || !slash[1]) { fclose(f); return -1; }
        char dir[512];
        size_t n = (size_t)(slash - core);
        if (n >= sizeof dir) { fclose(f); return -1; }
        memcpy(dir, core, n);
        dir[n] = '\0';
        fprintf(f, "cd ");
        quote(f, dir);
        fprintf(f, " && %s%s%s./", preload, preload[0] ? " " : "", audiodev);
        preload[0] = '\0';
        quote(f, slash + 1);
        if (rom_path) { fputc(' ', f); quote(f, rom_path); }
        fputc('\n', f);
    } else {
        const char *script = script_for(target);
        if (!script) { fclose(f); return -1; }

        /* Lid watcher beside a RetroArch game: on lid close it asks RetroArch to write its saves
           before stock suspends; stopped when RetroArch exits (F4 step 4). Written before the
           AUDIODEV prefix, which must stay right in front of RA_launch.sh. */
        int watch = target == LAUNCH_RETROARCH && core && lidwatch[0];
        if (watch) {
            quote(f, lidwatch);
            fprintf(f, " 2>>" REDUX_LOG " & W=$!; ");
        }
        if (!elf_dir_for(target)) fputs(audiodev, f);

        /* The stock launch scripts are bash (RA_launch.sh uses [[ ]] and declare -A);
           plain sh fails on them at once. bash also runs any POSIX sh script. */
        if (target == LAUNCH_RETROARCH) {
            if (!core) { fclose(f); return -1; }
            fprintf(f, "/bin/bash %s ", script);
            quote(f, core);
            fputc(' ', f);
            /* RA_launch.sh: $1 core, $2 ROM, $3 "auto".
               Without a ROM, "auto" would land in $2 and be taken as the ROM. */
            if (rom_path) { quote(f, rom_path); fprintf(f, " auto"); }
            if (watch) fprintf(f, "; kill $W 2>/dev/null");
            fputc('\n', f);
        } else if (target == LAUNCH_PPSSPP || target == LAUNCH_PCSX) {
            const char *dir = elf_dir_for(target);
            const char *name = strrchr(script, '/') + 1;
            fprintf(f, "cd ");
            quote(f, dir);
            fprintf(f, " && %s./%s ", audiodev, name);
            if (rom_path) quote(f, rom_path);
            fputc('\n', f);
        } else {
            fprintf(f, "/bin/bash %s ", script);
            if (rom_path) quote(f, rom_path);
            if (target == LAUNCH_OPENBOR) {
                /* openbor.sh only seeds the per-game cfg/controls and exits (queue 12b, #167);
                   the engine is OpenBOR.dge, started from its folder with the pak, as stock does
                   (no AUDIODEV, as stock). Both write on the card under the AGENTS.md exception
                   (decision 2026-11-14, option A). Exit codes and the last output go to redux.log. */
                fprintf(f, " >/tmp/redux-app.out 2>&1; rc=$?; "
                           "{ echo \"[openbor] script exit=$rc\"; tail -c 600 /tmp/redux-app.out; echo; } "
                           ">>" REDUX_LOG " 2>/dev/null; "
                           "cd /mnt/vendor/deep/openBOR && ./OpenBOR.dge ");
                quote(f, rom_path);
                fprintf(f, " >/tmp/redux-app.out 2>&1; rc=$?; "
                           "{ echo \"[openbor] engine exit=$rc\"; tail -c 1200 /tmp/redux-app.out; echo; } "
                           ">>" REDUX_LOG " 2>/dev/null; rm -f /tmp/redux-app.out");
            }
            fputc('\n', f);
        }
    }

    fclose(f);
    return 0;
}
