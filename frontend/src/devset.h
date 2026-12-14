#ifndef REDUX_DEVSET_H
#define REDUX_DEVSET_H

/* ReduxOS device settings that need root (Settings > Device; mainline only). The menu runs as the player,
   so it never writes them itself. Protocol: ReduxOS docs/settings.md (PR 95).
   - Keys and current values: `reduxos-settings list` (KEY=VALUE per line; empty = default).
   - Allowed values: `reduxos-settings choices KEY` (one per line).
   - Change: one line KEY=VALUE (KEY= resets) to /run/reduxos/request/setting, written to a temp file in the
     same directory and renamed, so the request appears whole. A root .path unit applies it.
   - Answer: /run/reduxos/setting.status, "<UTC time> ok KEY" or "<UTC time> refused [KEY]".
   Generic: a key ReduxOS adds later shows up without a menu change (label = the key). */

#include <stddef.h>

#define DEVSET_MAX 16
#define DEVSET_CHOICES_MAX 512

typedef struct {
    char key[40];
    char value[64];   /* current; "" = default */
} devset_row_t;

/* Tests: the command (default "reduxos-settings") and the run directory (default /run/reduxos). */
void devset_set_paths(const char *cmd, const char *run_dir);

/* Read keys and current values. Returns the count (0..max), -1 if the command failed. */
int devset_load(devset_row_t *out, int max);

/* The player-facing name of a key ("CPU governor"), or the key itself. */
const char *devset_label(const char *key);

/* Allowed values for KEY into a caller buffer (list[i] point inside buf). Returns the count, -1 on failure. */
int devset_choices(const char *key, char *buf, size_t bufsz, const char **list, int max);

/* Ask for KEY=VALUE (VALUE "" = reset). 0 = request written, -1 = bad key/value or not writable. */
int devset_request(const char *key, const char *value);

/* The status file's answer for KEY: 1 ok, 0 refused, -1 nothing about KEY yet. stamp gets its time (may be NULL). */
int devset_status(const char *key, char *stamp, size_t n);

#endif
