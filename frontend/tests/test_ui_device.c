/* Settings > Device on ReduxOS (ui.c with REDUX_PLATFORM_MAINLINE): the row, Left/Right among the choices,
   A writes the request, the status answer shows. Fake reduxos-settings; no device, no root. Exit 0 = pass. */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "ui.h"
#include "grid.h"
#include "devset.h"
#include "apps.h"
#include "launcher.h"

static int fails;
static void expect(int ok, const char *what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what); if (!ok) fails++; }
static void press(logical_button_t b) { ui_button(b, 1, 1); ui_button(b, 0, 2); }
static void put(const char *path, const char *text) { FILE *f = fopen(path, "w"); fputs(text, f); fclose(f); }
static int screen_has(const char *s) { static char d[8192]; ui_draw(); grid_dump(d, sizeof d); return strstr(d, s) != NULL; }

int main(void) {
    if (system("rm -rf /tmp/redux-uidev && mkdir -p /tmp/redux-uidev/run/request") != 0) return 2;
    put("/tmp/redux-uidev/rs",
        "#!/bin/sh\n"
        "case $1 in\n"
        " list) printf 'system.cpugovernor=\\nsystem.turbo=off\\n' ;;\n"
        " choices) case $2 in system.turbo) printf 'off\\non\\n' ;; *) printf 'schedutil\\nperformance\\n' ;; esac ;;\n"
        "esac\n");
    chmod("/tmp/redux-uidev/rs", 0755);
    devset_set_paths("/tmp/redux-uidev/rs", "/tmp/redux-uidev/run");

    ui_init();
    for (int i = 0; i < 8; i++) press(LB_DOWN);      /* Main: Settings */
    press(LB_A);
    expect(ui_screen() == SCREEN_SETTINGS, "Settings open");
    for (int i = 0; i < 13; i++) press(LB_DOWN);
    expect(screen_has("Device"), "Settings lists Device on ReduxOS");
    press(LB_A);
    expect(ui_screen() == SCREEN_DEVICE, "A opens Settings > Device");
    expect(screen_has("CPU governor      < (default) >"), "unset key shows (default)");
    expect(screen_has("CPU turbo (1512)  < off >"), "current value shown");
    press(LB_DOWN); press(LB_RIGHT);
    expect(screen_has("CPU turbo (1512)  < on > *"), "Right picks the next choice, marked pending");
    press(LB_A);
    char got[64] = "";
    FILE *f = fopen("/tmp/redux-uidev/run/request/setting", "r");
    if (f) { if (!fgets(got, sizeof got, f)) got[0] = '\0'; fclose(f); }
    expect(strcmp(got, "system.turbo=on\n") == 0, "A writes system.turbo=on");
    expect(screen_has("Applying CPU turbo (1512)"), "waiting message");
    put("/tmp/redux-uidev/run/setting.status", "2026-12-14T05:40:00Z ok system.turbo\n");
    ui_tick(500);
    expect(screen_has("CPU turbo (1512): applied."), "status answer shown");
    press(LB_RIGHT); press(LB_A);
    put("/tmp/redux-uidev/run/setting.status", "2026-12-14T05:41:00Z refused system.turbo\n");
    ui_tick(600);
    expect(screen_has("refused."), "a refusal is shown");
    press(LB_UP); press(LB_A);
    expect(screen_has("pick a value first"), "A without a new value asks for one");
    press(LB_LEFT);
    expect(screen_has("< performance > *"), "Left wraps to the last choice");
    /* Settings > Task Monitor runs the ReduxOS tool script through redux-run APPS, not stock's /tmp/redux-term. */
    if (system("mkdir -p '/tmp/redux-uidev/root/usr/share/reduxos/tools' && "
               "touch '/tmp/redux-uidev/root/usr/share/reduxos/tools/Task Monitor.sh'") != 0) fails++;
    apps_set_root("/tmp/redux-uidev/root");
    launcher_set_next_path("/tmp/redux-uidev/next");
    press(LB_B);
    expect(ui_screen() == SCREEN_SETTINGS, "B goes back to Settings");
    for (int i = 0; i < 8; i++) press(LB_DOWN);   /* back() starts at row 0; row 8 is Task Monitor */
    press(LB_A);
    got[0] = '\0';
    f = fopen("/tmp/redux-uidev/next", "r");
    if (f) { if (!fgets(got, sizeof got, f)) got[0] = '\0'; fclose(f); }
    expect(strcmp(got, "APPS\t/usr/share/reduxos/tools/Task Monitor.sh\n") == 0, "Task Monitor asks redux-run APPS for the tool");
    /* Settings > Network Setup (row 7) runs iwctl's tool; Bluetooth (row 5) has no script here, so it says so. */
    if (system("touch '/tmp/redux-uidev/root/usr/share/reduxos/tools/Network Setup.sh'") != 0) fails++;
    remove("/tmp/redux-uidev/next");
    ui_init();
    for (int i = 0; i < 8; i++) press(LB_DOWN);
    press(LB_A);
    for (int i = 0; i < 7; i++) press(LB_DOWN);
    press(LB_A);
    got[0] = '\0';
    f = fopen("/tmp/redux-uidev/next", "r");
    if (f) { if (!fgets(got, sizeof got, f)) got[0] = '\0'; fclose(f); }
    expect(strcmp(got, "APPS\t/usr/share/reduxos/tools/Network Setup.sh\n") == 0, "Network Setup asks redux-run APPS for iwctl's tool");
    remove("/tmp/redux-uidev/next");
    ui_init();
    for (int i = 0; i < 8; i++) press(LB_DOWN);
    press(LB_A);
    for (int i = 0; i < 5; i++) press(LB_DOWN);
    press(LB_A);
    expect(screen_has("Not installed on this device"), "Bluetooth without its tool says Not installed");
    expect(access("/tmp/redux-uidev/next", F_OK) != 0, "and requests nothing");
    /* Settings > Owner Access (row 14, ReduxOS only) runs the owner-password tool. */
    if (system("touch '/tmp/redux-uidev/root/usr/share/reduxos/tools/Owner Access.sh'") != 0) fails++;
    ui_init();
    for (int i = 0; i < 8; i++) press(LB_DOWN);
    press(LB_A);
    for (int i = 0; i < 14; i++) press(LB_DOWN);
    expect(screen_has("Owner Access"), "Settings lists Owner Access on ReduxOS");
    press(LB_A);
    got[0] = '\0';
    f = fopen("/tmp/redux-uidev/next", "r");
    if (f) { if (!fgets(got, sizeof got, f)) got[0] = '\0'; fclose(f); }
    expect(strcmp(got, "APPS\t/usr/share/reduxos/tools/Owner Access.sh\n") == 0, "Owner Access asks redux-run APPS for its tool");
    if (system("rm -rf /tmp/redux-uidev") != 0) fails++;
    printf("%d failed\n", fails);
    return fails ? 1 : 0;
}
