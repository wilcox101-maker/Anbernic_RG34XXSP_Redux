/* See optpkg.h. */
#define _POSIX_C_SOURCE 200809L
#include "optpkg.h"
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char g_root[160] = "/run/reduxos";

void optpkg_set_root(const char *dir) { snprintf(g_root, sizeof g_root, "%s", dir ? dir : "/run/reduxos"); }

int optpkg_name_ok(const char *name) {
    if (!name || !name[0] || name[0] == '-') return 0;
    size_t n = strlen(name);
    if (n >= OPTPKG_NAME_MAX) return 0;
    for (size_t i = 0; i < n; i++) {
        char c = name[i];
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-')) return 0;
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
    char dir[200];
    snprintf(dir, sizeof dir, "%s/optional", g_root);
    DIR *d = opendir(dir);
    if (!d) return 0;
    int n = 0;
    struct dirent *e;
    while (n < max && n < OPTPKG_MAX && (e = readdir(d)) != NULL) {
        size_t len = strlen(e->d_name);
        if (len <= 6 || strcmp(e->d_name + len - 6, ".state") != 0 || len - 6 >= OPTPKG_NAME_MAX) continue;
        optpkg_t p;
        memcpy(p.name, e->d_name, len - 6);
        p.name[len - 6] = '\0';
        if (!optpkg_name_ok(p.name)) continue;
        char path[300], line[96] = "";
        snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
        FILE *f = fopen(path, "r");
        if (!f) continue;
        char *ok = fgets(line, sizeof line, f);
        fclose(f);
        if (!ok || parse_state(line, &p) != 0) continue;
        out[n++] = p;
    }
    closedir(d);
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
