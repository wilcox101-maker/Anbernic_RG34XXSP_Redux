#ifndef REDUX_FAVORITES_H
#define REDUX_FAVORITES_H

/* Game Room Favorites (#185 item 19). One list across both cards, kept on the data partition
   (/mnt/data/redux/favorites on the device, never the Roms card). Each entry remembers what the
   ROM list knew when it was added: system key, the entry's own core (Ports) and whether it is a
   card script, so it launches the same way from Favorites.
   File: one line per game, "key<TAB>script(0/1)<TAB>core or -<TAB>full path". */

#define FAVORITES_MAX 256

/* Tests: use another file. NULL = the default path. Forgets what was loaded. */
void favorites_set_path(const char *path);

/* Load from the file (once; later calls reuse it). Missing file = empty list. */
void favorites_load(void);

int favorites_count(void);
const char *favorites_key(int i);
const char *favorites_path(int i);
const char *favorites_core(int i);     /* NULL when the entry has no core of its own */
int favorites_is_script(int i);
/* Display name: file name without folders and extension. */
const char *favorites_name(int i);

/* Index of path in the list, or -1. */
int favorites_find(const char *path);

/* Add (if absent) or remove (if present), then save. Returns 1 = now a favorite,
   0 = removed, -1 = could not save (nothing changed), -2 = list full. */
int favorites_toggle(const char *key, const char *path, const char *core, int is_script);

/* Remove entry i and save. 0 = done, -1 = could not save (nothing changed). */
int favorites_remove(int i);

#endif
