#define _POSIX_C_SOURCE 200809L
#include "volume.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include "statedir.h"

#ifdef REDUX_STATE_DIR
#define VOLUME_PATH REDUX_STATE_DIR "/volume"
#else
#define VOLUME_PATH "/tmp/redux.volume"
#endif

static volume_run_fn g_run;
static const char *g_path;
static int g_level = VOLUME_MAX;
static char g_last[80];

void volume_set_run(volume_run_fn fn) { g_run = fn; }
void volume_set_path(const char *path) { g_path = path; }
int volume_get(void) { return g_level; }
const char *volume_last_command(void) { return g_last; }

static const char *path(void) { return g_path ? g_path : VOLUME_PATH; }

static void save(void) {
#ifdef REDUX_STATE_DIR
    if (!g_path && mkdir(REDUX_STATE_DIR, 0755) != 0 && errno != EEXIST) return;
#endif
    FILE *f = fopen(path(), "w");
    if (!f) return;
    fprintf(f, "%d\n", g_level);
    fclose(f);
}

int volume_apply(void) {
#ifdef REDUX_PLATFORM_MAINLINE
    /* R21 A1/A2: card by id (Codec), control "Line Out"; percent, because the mainline TLV range
       is not the stock 0-31 (to re-check on the device, K15). */
    snprintf(g_last, sizeof g_last, "amixer -q -c Codec sset 'Line Out' %d%%", g_level * 100 / VOLUME_MAX);
#else
    snprintf(g_last, sizeof g_last, "amixer sset 'lineout volume' %d", g_level);
#endif
    if (g_run) return g_run(g_last);
#if defined(REDUX_PLATFORM_STOCK) || defined(REDUX_PLATFORM_MAINLINE)
    pid_t pid = fork();
    if (pid < 0) return -1;
    if (pid == 0) {
        /* amixer prints the whole control on every call; keep it out of redux.log (#185). */
        if (!freopen("/dev/null", "w", stdout)) _exit(126);
        execlp("sh", "sh", "-c", g_last, (char *)NULL);
        _exit(127);
    }
    int st = 0;
    if (waitpid(pid, &st, 0) < 0) return -1;
    return (WIFEXITED(st) && WEXITSTATUS(st) == 0) ? 0 : -1;
#else
    return -1;   /* a desktop build must not touch the host mixer */
#endif
}

void volume_reset(void) { remove(path()); }

int volume_step(int dir) {
    int next = g_level + (dir > 0 ? 1 : dir < 0 ? -1 : 0);
    if (next < VOLUME_MIN) next = VOLUME_MIN;
    if (next > VOLUME_MAX) next = VOLUME_MAX;
    g_level = next;
    save();
    volume_apply();
    return g_level;
}

void volume_load(void) {
    FILE *f = fopen(path(), "r");
    if (!f) return;
    int n = g_level;
    if (fscanf(f, "%d", &n) == 1) {
        if (n < VOLUME_MIN) n = VOLUME_MIN;
        if (n > VOLUME_MAX) n = VOLUME_MAX;
        g_level = n;
    }
    fclose(f);
    volume_apply();
}
