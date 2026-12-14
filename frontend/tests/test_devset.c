/* Settings > Device backend (devset.c) against a fake reduxos-settings and run dir. No device, no root.
   Exit 0 = pass. */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "devset.h"

static int fails;
static void expect(int ok, const char *what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what); if (!ok) fails++; }
static void put(const char *path, const char *text) { FILE *f = fopen(path, "w"); fputs(text, f); fclose(f); }
static void slurp(const char *path, char *buf, size_t n) {
    FILE *f = fopen(path, "r"); buf[0] = '\0';
    if (f) { size_t r = fread(buf, 1, n - 1, f); buf[r] = '\0'; fclose(f); }
}

int main(void) {
    const char *T = "/tmp/redux-devset-test";
    if (system("rm -rf /tmp/redux-devset-test && mkdir -p /tmp/redux-devset-test/run/request") != 0) return 2;
    put("/tmp/redux-devset-test/rs",
        "#!/bin/sh\n"
        "case $1 in\n"
        " list) printf 'system.cpugovernor=performance\\nsystem.turbo=\\nsystem.timezone=America/Detroit\\nbad key=x\\n' ;;\n"
        " choices) case $2 in system.turbo) printf 'off\\non\\n' ;; system.cpugovernor) printf 'schedutil\\nperformance\\nevil;rm\\n' ;; *) exit 2 ;; esac ;;\n"
        " *) exit 2 ;;\n"
        "esac\n");
    chmod("/tmp/redux-devset-test/rs", 0755);
    devset_set_paths("/tmp/redux-devset-test/rs", "/tmp/redux-devset-test/run");
    (void)T;

    devset_row_t r[DEVSET_MAX];
    int n = devset_load(r, DEVSET_MAX);
    expect(n == 3, "list: three valid keys (a key with a space is dropped)");
    expect(n == 3 && strcmp(r[0].key, "system.cpugovernor") == 0 && strcmp(r[0].value, "performance") == 0, "key and value");
    expect(n == 3 && r[1].value[0] == '\0', "empty value = default");
    expect(strcmp(devset_label("system.turbo"), "CPU turbo (1512)") == 0, "known key has a label");
    expect(strcmp(devset_label("system.newthing"), "system.newthing") == 0, "unknown key shows as itself");

    char buf[256]; const char *c[8];
    int k = devset_choices("system.cpugovernor", buf, sizeof buf, c, 8);
    expect(k == 2 && strcmp(c[0], "schedutil") == 0 && strcmp(c[1], "performance") == 0, "choices; unsafe value dropped");
    expect(devset_choices("x;y", buf, sizeof buf, c, 8) == -1, "unsafe key never reaches the shell");

    char got[128];
    expect(devset_request("system.turbo", "on") == 0, "request written");
    slurp("/tmp/redux-devset-test/run/request/setting", got, sizeof got);
    expect(strcmp(got, "system.turbo=on\n") == 0, "request is one KEY=VALUE line");
    expect(devset_request("system.turbo", "") == 0, "reset request written");
    slurp("/tmp/redux-devset-test/run/request/setting", got, sizeof got);
    expect(strcmp(got, "system.turbo=\n") == 0, "reset is KEY=");
    expect(devset_request("system.turbo", "on\nsystem.x=1") == -1, "newline in a value refused");
    expect(devset_request("a=b", "on") == -1, "= in a key refused");
    expect(system("ls -A /tmp/redux-devset-test/run/request | grep -q '^\\.setting'") != 0, "no temp file left behind");

    char st[40];
    expect(devset_status("system.turbo", st, sizeof st) == -1, "no status file yet");
    put("/tmp/redux-devset-test/run/setting.status", "2026-12-14T05:30:00Z ok system.turbo\n");
    expect(devset_status("system.turbo", st, sizeof st) == 1 && strcmp(st, "2026-12-14T05:30:00Z") == 0, "ok + time");
    expect(devset_status("system.timezone", st, sizeof st) == -1, "an answer about another key is not ours");
    put("/tmp/redux-devset-test/run/setting.status", "2026-12-14T05:31:00Z refused system.turbo\n");
    expect(devset_status("system.turbo", NULL, 0) == 0, "refused");
    put("/tmp/redux-devset-test/run/setting.status", "2026-12-14T05:32:00Z refused\n");
    expect(devset_status("system.turbo", NULL, 0) == 0, "malformed-request refusal counts");

    devset_set_paths("/nonexistent/reduxos-settings", "/tmp/redux-devset-test/run");
    expect(devset_load(r, DEVSET_MAX) == -1, "missing command = not available");
    if (system("rm -rf /tmp/redux-devset-test") != 0) fails++;
    return fails ? 1 : 0;
}
