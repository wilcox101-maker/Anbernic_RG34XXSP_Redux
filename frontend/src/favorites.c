/* See favorites.h. */
#define _POSIX_C_SOURCE 200809L
#include "favorites.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include "statedir.h"
#ifdef REDUX_STATE_DIR
#define FAV_DIR  REDUX_STATE_DIR
#define FAV_PATH FAV_DIR "/favorites"
#else
#define FAV_PATH "/tmp/redux.favorites"
#endif

#define KEY_MAX  32
#define CORE_MAX 96
#define PATH_MAX_ 512
#define NAME_MAX_ 128

typedef struct {
    char key[KEY_MAX];
    char core[CORE_MAX];   /* "" = none */
    char path[PATH_MAX_];
    char name[NAME_MAX_];
    int script;
} fav_t;

static fav_t g_fav[FAVORITES_MAX];
static int g_n, g_loaded;
static const char *g_path = FAV_PATH;

void favorites_set_path(const char *path) {
    g_path = path ? path : FAV_PATH;
    g_n = 0;
    g_loaded = 0;
}

/* Bounded copy (lengths are checked before; this only keeps the compiler sure of it). */
static void copy(char *dst, size_t n, const char *src) {
    size_t l = strlen(src);
    if (l >= n) l = n - 1;
    memcpy(dst, src, l);
    dst[l] = '\0';
}

static void make_name(fav_t *f) {
    const char *base = strrchr(f->path, '/');
    base = base ? base + 1 : f->path;
    copy(f->name, sizeof f->name, base);
    char *dot = strrchr(f->name, '.');
    if (dot && dot != f->name) *dot = '\0';
}

void favorites_load(void) {
    if (g_loaded) return;
    g_loaded = 1;
    g_n = 0;
    FILE *fp = fopen(g_path, "r");
    if (!fp) return;
    char line[KEY_MAX + CORE_MAX + PATH_MAX_ + 16];
    while (g_n < FAVORITES_MAX && fgets(line, sizeof line, fp)) {
        line[strcspn(line, "\r\n")] = '\0';
        char *key = line, *scr = strchr(key, '\t');
        if (!scr) continue;
        *scr++ = '\0';
        char *core = strchr(scr, '\t');
        if (!core) continue;
        *core++ = '\0';
        char *path = strchr(core, '\t');
        if (!path) continue;
        *path++ = '\0';
        if (!key[0] || path[0] != '/' || strlen(key) >= KEY_MAX || strlen(core) >= CORE_MAX
            || strlen(path) >= PATH_MAX_ || favorites_find(path) >= 0)
            continue;
        fav_t *f = &g_fav[g_n++];
        copy(f->key, sizeof f->key, key);
        copy(f->core, sizeof f->core, strcmp(core, "-") == 0 ? "" : core);
        copy(f->path, sizeof f->path, path);
        f->script = scr[0] == '1';
        make_name(f);
    }
    fclose(fp);
}

/* Write all entries to <path>.new, then rename over the file. */
static int save(void) {
    char tmp[600];
    snprintf(tmp, sizeof tmp, "%s.new", g_path);
#ifdef REDUX_STATE_DIR
    if (strcmp(g_path, FAV_PATH) == 0 && mkdir(FAV_DIR, 0755) != 0 && errno != EEXIST) return -1;
#endif
    FILE *fp = fopen(tmp, "w");
    if (!fp) return -1;
    for (int i = 0; i < g_n; i++)
        fprintf(fp, "%s\t%d\t%s\t%s\n", g_fav[i].key, g_fav[i].script,
                g_fav[i].core[0] ? g_fav[i].core : "-", g_fav[i].path);
    if (fclose(fp) != 0 || rename(tmp, g_path) != 0) { remove(tmp); return -1; }
    return 0;
}

int favorites_count(void) { favorites_load(); return g_n; }

static const fav_t *at(int i) {
    favorites_load();
    return (i >= 0 && i < g_n) ? &g_fav[i] : NULL;
}
const char *favorites_key(int i)  { const fav_t *f = at(i); return f ? f->key : ""; }
const char *favorites_path(int i) { const fav_t *f = at(i); return f ? f->path : ""; }
const char *favorites_name(int i) { const fav_t *f = at(i); return f ? f->name : ""; }
const char *favorites_core(int i) { const fav_t *f = at(i); return (f && f->core[0]) ? f->core : NULL; }
int favorites_is_script(int i)    { const fav_t *f = at(i); return f ? f->script : 0; }

int favorites_find(const char *path) {
    if (!path) return -1;
    for (int i = 0; i < g_n; i++)
        if (strcmp(g_fav[i].path, path) == 0) return i;
    return -1;
}

int favorites_remove(int i) {
    favorites_load();
    if (i < 0 || i >= g_n) return -1;
    fav_t gone = g_fav[i];
    memmove(&g_fav[i], &g_fav[i + 1], (size_t)(g_n - i - 1) * sizeof g_fav[0]);
    g_n--;
    if (save() != 0) {   /* put it back: the list on screen matches the file */
        memmove(&g_fav[i + 1], &g_fav[i], (size_t)(g_n - i) * sizeof g_fav[0]);
        g_fav[i] = gone;
        g_n++;
        return -1;
    }
    return 0;
}

int favorites_toggle(const char *key, const char *path, const char *core, int is_script) {
    favorites_load();
    if (!key || !path || !key[0] || path[0] != '/') return -1;
    int i = favorites_find(path);
    if (i >= 0) return favorites_remove(i) == 0 ? 0 : -1;
    if (g_n >= FAVORITES_MAX) return -2;
    if (strlen(key) >= KEY_MAX || strlen(path) >= PATH_MAX_ || (core && strlen(core) >= CORE_MAX)
        || strpbrk(path, "\t\n") || (core && strpbrk(core, "\t\n")))
        return -1;
    fav_t *f = &g_fav[g_n];
    copy(f->key, sizeof f->key, key);
    copy(f->core, sizeof f->core, core ? core : "");
    copy(f->path, sizeof f->path, path);
    f->script = is_script ? 1 : 0;
    make_name(f);
    g_n++;
    if (save() != 0) { g_n--; return -1; }
    return 1;
}
