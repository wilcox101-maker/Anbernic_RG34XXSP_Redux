/* Desktop test for the ReduxOS launch contract, menu side (ReduxOS docs/launch-contract.md):
   systems from `redux-run --list`, the launch request line, and ROM listing by the contract's extensions.
   Built by CMake as `test_contract`; run it, exit code 0 = pass. No device, no SDL. */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "launcher.h"
#include "romscan.h"
#include "systems.h"

static int failures;
static void check(int ok, const char *label) {
    printf("%s %s\n", ok ? "ok  " : "FAIL", label);
    if (!ok) failures++;
}

static void touch(const char *p) { FILE *f = fopen(p, "w"); if (f) fclose(f); }

static int request_is(launch_target_t t, const char *sys, const char *path, const char *want) {
    const char *req = "test_contract.request";
    remove(req);
    launcher_set_next_path(req);
    int rc = launcher_start(t, sys, path);
    char got[512] = "";
    FILE *f = fopen(req, "r");
    if (f) { if (!fgets(got, sizeof got, f)) got[0] = '\0'; fclose(f); }
    remove(req);
    return want ? (rc == 0 && strcmp(got, want) == 0) : rc == -1;
}

int main(void) {
    /* Built-in table until a contract is loaded. */
    check(systems_lookup("GBA") && systems_lookup("GBA")->target == LAUNCH_RETROARCH, "built-in table by default");
    check(systems_label("GBA") == NULL, "no label without a contract");

    const char *list =
        "GBA\tGame Boy Advance\tready\t/x/mgba_libretro.so\tgba;zip\n"
        "MD\tSega Genesis/Mega Drive\tready\t/x/picodrive_libretro.so\tmd;gen;bin;smd;zip\n"
        "PS\tSony PlayStation\tno-core\tpcsx_rearmed\tcue;chd\n"
        "OPENBOR\tOpenBOR\tportmaster\tPortMaster\tpak\n"
        "PORTS\tPorts (PortMaster)\tready\tredux-launch\tsh\n"
        "../X\tBad\tready\tx\tzip\n"
        "TRUNC\tno state\n";
    FILE *f = fmemopen((void *)list, strlen(list), "r");
    int n = systems_load_contract(f);
    fclose(f);
    check(n == 3, "only ready rows with a safe name are kept (3)");
    const system_entry_t *s = systems_lookup("GBA");
    check(s && s->target == LAUNCH_REDUX_RUN && strcmp(s->core_or_path, "GBA") == 0, "GBA -> redux-run GBA");
    check(systems_lookup("PS") == NULL, "no-core system is not offered");
    check(systems_lookup("OPENBOR") == NULL, "portmaster system is not offered");
    check(systems_lookup("NES") == NULL, "stock-only name is gone once the contract is loaded");
    check(systems_label("MD") && strcmp(systems_label("MD"), "Sega Genesis/Mega Drive") == 0, "label from systems.tsv");
    check(systems_exts("GBA") && strcmp(systems_exts("GBA"), "gba;zip") == 0, "extensions from systems.tsv");

    check(request_is(LAUNCH_REDUX_RUN, "GBA", "/roms/GBA/It's $HOME.gba", "GBA\t/roms/GBA/It's $HOME.gba\n"),
          "request line is SYSTEM<TAB>PATH, path literal");
    check(request_is(LAUNCH_REDUX_RUN, "GBA", "/roms/GBA/a\tb.gba", NULL), "tab in path refused");
    check(request_is(LAUNCH_REDUX_RUN, "GBA", "/roms/GBA/a\nrm.gba", NULL), "newline in path refused");
    check(request_is(LAUNCH_REDUX_RUN, "../GBA", "/roms/GBA/a.gba", NULL), "slash in system refused");
    check(request_is(LAUNCH_REDUX_RUN, "GBA", NULL, NULL), "no path refused");

    /* ROM listing follows the contract's extensions: a Genesis .md is a game, a readme is not. */
    char root[] = "/tmp/redux-contract-XXXXXX";
    if (!mkdtemp(root)) { perror("mkdtemp"); return 1; }
    char p[512];
    snprintf(p, sizeof p, "%s/MD", root); mkdir(p, 0755);
    snprintf(p, sizeof p, "%s/MD/Sonic.md", root); touch(p);
    snprintf(p, sizeof p, "%s/MD/readme.txt", root); touch(p);
    snprintf(p, sizeof p, "%s/GBA", root); mkdir(p, 0755);
    snprintf(p, sizeof p, "%s/GBA/notes.md", root); touch(p);
    snprintf(p, sizeof p, "%s/PS", root); mkdir(p, 0755);
    snprintf(p, sizeof p, "%s/PS/disc.chd", root); touch(p);
    romscan_load(root);
    int md = romscan_index_of("MD");
    check(romscan_systems() == 1, "one system listed (GBA has no games, PS has no core)");
    check(md >= 0 && romscan_roms(md) == 1 && strcmp(romscan_rom_name(md, 0), "Sonic") == 0, "MD lists Sonic.md only");
    check(md >= 0 && strcmp(romscan_title(md), "Sega Genesis/Mega Drive") == 0, "system title from the contract");
    snprintf(p, sizeof p, "rm -rf '%s'", root);
    if (system(p) != 0) fprintf(stderr, "warning: could not remove %s\n", root);

    printf(failures ? "%d FAILED\n" : "all passed\n", failures);
    return failures ? 1 : 0;
}
