/* See optpkg.h. */
#define _POSIX_C_SOURCE 200809L
#include "optpkg.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static char g_tsv[200] = "/var/lib/reduxos/optional-apps.tsv";
static char g_root[160] = "/run/reduxos";

void optpkg_set_paths(const char *tsv, const char *run_dir) {
    snprintf(g_tsv, sizeof g_tsv, "%s", tsv ? tsv : "/var/lib/reduxos/optional-apps.tsv");
    snprintf(g_root, sizeof g_root, "%s", run_dir ? run_dir : "/run/reduxos");
}

int optpkg_name_ok(const char *name) {
    if (!name) return 0;
    size_t n = strlen(name);
    if (n < 2 || n >= OPTPKG_NAME_MAX) return 0;
    if (!((name[0] >= 'a' && name[0] <= 'z') || (name[0] >= '0' && name[0] <= '9'))) return 0;
    if (strstr(name, "..")) return 0;
    for (size_t i = 0; i < n; i++) {
        char c = name[i];
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '+' || c == '.')) return 0;
    }
    return 1;
}

static int by_name(const void *a, const void *b) {
    return strcmp(((const optpkg_t *)a)->name, ((const optpkg_t *)b)->name);
}

static int parse_state(const char *line, optpkg_t *p) {
    p->reason[0] = '\0';
    if (strncmp(line, "installed", 9) == 0 && (line[9] == '\0' || line[9] == '\n')) p->state = OPT_INSTALLED;
    else if (strncmp(line, "available", 9) == 0 && (line[9] == '\0' || line[9] == '\n')) p->state = OPT_AVAILABLE;
    else if (strncmp(line, "installing", 10) == 0 && (line[10] == '\0' || line[10] == '\n')) p->state = OPT_INSTALLING;
    else if (strncmp(line, "failed", 6) == 0 && (line[6] == '\0' || line[6] == ' ' || line[6] == '\n')) {
        p->state = OPT_FAILED;
        const char *r = line[6] == ' ' ? line + 7 : "unknown";
        snprintf(p->reason, sizeof p->reason, "%.63s", r);
        p->reason[strcspn(p->reason, "\r\n")] = '\0';
        if (!p->reason[0]) snprintf(p->reason, sizeof p->reason, "unknown");
    } else return -1;
    return 0;
}

int optpkg_scan(optpkg_t *out, int max) {
    FILE *f = fopen(g_tsv, "r");
    if (!f) return 0;
    int n = 0;
    char line[256];
    while (n < max && n < OPTPKG_MAX && fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = '\0';
        char *state = strchr(line, '\t');
        if (!state) continue;
        *state++ = '\0';
        char *reason = strchr(state, '\t');
        if (reason) *reason++ = '\0';
        optpkg_t p;
        if (!optpkg_name_ok(line)) continue;
        snprintf(p.name, sizeof p.name, "%.31s", line);   /* optpkg_name_ok: < 32 */
        char st[96];
        if (strcmp(state, "failed") == 0) snprintf(st, sizeof st, "failed %.80s", reason && reason[0] ? reason : "unknown");
        else snprintf(st, sizeof st, "%.20s", state);
        if (parse_state(st, &p) != 0) continue;
        int dup = 0;
        for (int i = 0; i < n; i++) if (strcmp(out[i].name, p.name) == 0) dup = 1;
        if (!dup) out[n++] = p;
    }
    fclose(f);
    qsort(out, (size_t)n, sizeof out[0], by_name);
    return n;
}

int optpkg_request_install(const char *name) {
    if (!optpkg_name_ok(name)) return -1;
    char path[260];
    snprintf(path, sizeof path, "%s/request/install-%s", g_root, name);
    FILE *f = fopen(path, "w");
    if (!f) return -1;
    return fclose(f) == 0 ? 0 : -1;
}

int optpkg_requested(const char *name) {
    if (!optpkg_name_ok(name)) return 0;
    char path[260];
    struct stat st;
    snprintf(path, sizeof path, "%s/request/install-%s", g_root, name);
    return stat(path, &st) == 0 && S_ISREG(st.st_mode);
}
