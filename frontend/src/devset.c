/* See devset.h. */
#define _POSIX_C_SOURCE 200809L
#include "devset.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static char g_cmd[128] = "reduxos-settings";
static char g_run[128] = "/run/reduxos";

void devset_set_paths(const char *cmd, const char *run_dir) {
    snprintf(g_cmd, sizeof g_cmd, "%s", cmd ? cmd : "reduxos-settings");
    snprintf(g_run, sizeof g_run, "%s", run_dir ? run_dir : "/run/reduxos");
}

static void chomp(char *s) { size_t l = strlen(s); while (l && (s[l - 1] == '\n' || s[l - 1] == '\r')) s[--l] = '\0'; }

/* Keys and values cross into a root request: keep them to the characters ReduxOS keys and values use
   (zone names have '/', '+', '-', '_'). No '=', no whitespace, no newline. */
static int token_ok(const char *s, int allow_empty) {
    if (!*s) return allow_empty;
    for (; *s; s++) {
        char c = *s;
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
              c == '.' || c == '_' || c == '-' || c == '+' || c == '/'))
            return 0;
    }
    return 1;
}

int devset_load(devset_row_t *out, int max) {
    char cmd[200];
    snprintf(cmd, sizeof cmd, "%s list 2>/dev/null", g_cmd);
    FILE *p = popen(cmd, "r");
    if (!p) return -1;
    char line[160];
    int n = 0;
    while (n < max && fgets(line, sizeof line, p)) {
        chomp(line);
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = '\0';
        size_t kl = strlen(line), vl = strlen(eq + 1);
        if (!token_ok(line, 0) || kl >= sizeof out[n].key || vl >= sizeof out[n].value) continue;
        memcpy(out[n].key, line, kl + 1);
        memcpy(out[n].value, eq + 1, vl + 1);
        n++;
    }
    int rc = pclose(p);
    return (rc != 0 && n == 0) ? -1 : n;
}

const char *devset_label(const char *key) {
    static const struct { const char *k, *l; } names[] = {
        { "system.cpugovernor", "CPU governor" },  { "system.turbo", "CPU turbo (1512)" },
        { "system.gpumaxfreq", "GPU max clock" },  { "system.threads", "CPU cores" },
        { "system.suspendmode", "Sleep" },         { "system.timezone", "Time zone" },
        { "wifi.enabled", "Wi-Fi" },               { "bluetooth.enabled", "Bluetooth" },
    };
    for (size_t i = 0; i < sizeof names / sizeof names[0]; i++)
        if (strcmp(names[i].k, key) == 0) return names[i].l;
    return key;
}

int devset_choices(const char *key, char *buf, size_t bufsz, const char **list, int max) {
    if (!token_ok(key, 0)) return -1;
    char cmd[200];
    snprintf(cmd, sizeof cmd, "%s choices '%s' 2>/dev/null", g_cmd, key);
    FILE *p = popen(cmd, "r");
    if (!p) return -1;
    size_t used = 0;
    int n = 0;
    char line[128];
    while (n < max && fgets(line, sizeof line, p)) {
        chomp(line);
        size_t l = strlen(line);
        if (!l || !token_ok(line, 0) || used + l + 1 > bufsz) continue;
        memcpy(buf + used, line, l + 1);
        list[n++] = buf + used;
        used += l + 1;
    }
    int rc = pclose(p);
    return (rc != 0 && n == 0) ? -1 : n;
}

int devset_request(const char *key, const char *value) {
    if (!token_ok(key, 0) || !token_ok(value, 1)) return -1;
    char dir[160], tmp[200], dst[200];
    snprintf(dir, sizeof dir, "%s/request", g_run);
    snprintf(tmp, sizeof tmp, "%s/.setting.%ld", dir, (long)getpid());
    snprintf(dst, sizeof dst, "%s/setting", dir);
    FILE *f = fopen(tmp, "w");
    if (!f) return -1;
    int ok = fprintf(f, "%s=%s\n", key, value) > 0;
    ok = (fclose(f) == 0) && ok;
    if (!ok || rename(tmp, dst) != 0) { unlink(tmp); return -1; }
    return 0;
}

int devset_status(const char *key, char *stamp, size_t n) {
    char path[200], line[200];
    snprintf(path, sizeof path, "%s/setting.status", g_run);
    FILE *f = fopen(path, "r");
    if (!f) return -1;
    int r = -1;
    if (fgets(line, sizeof line, f)) {
        chomp(line);
        char t[40], res[16], k[64] = "";
        int got = sscanf(line, "%39s %15s %63s", t, res, k);
        int mine = got == 3 ? strcmp(k, key) == 0 : got == 2;   /* "refused" alone = a malformed request */
        if (got >= 2 && mine) {
            r = strcmp(res, "ok") == 0 ? 1 : 0;
            if (stamp) snprintf(stamp, n, "%s", t);
        }
    }
    fclose(f);
    return r;
}
