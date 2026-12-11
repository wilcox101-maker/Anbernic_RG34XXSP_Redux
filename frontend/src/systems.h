#ifndef REDUX_SYSTEMS_H
#define REDUX_SYSTEMS_H

#include "launcher.h"
#include <stdio.h>

/* Per-system launch table. Maps a system name to a RetroArch core or a .dge path. */

typedef struct {
    const char *name;          /* folder / display name */
    launch_target_t target;
    const char *core_or_path;  /* RetroArch core or .dge binary */
} system_entry_t;

/* Lookup by system name. Returns NULL if unknown. */
const system_entry_t *systems_lookup(const char *name);

/* ReduxOS launch contract (mainline): replace the built-in table with the systems ReduxOS says are
   ready. `list` is `redux-run --list` output (folder<TAB>label<TAB>state<TAB>runner<TAB>exts per line); only
   `ready` rows are kept, each as LAUNCH_REDUX_RUN with core_or_path = the folder. Returns the number of
   systems kept, or -1 (table unchanged) if nothing could be read. */
int systems_load_contract(FILE *list);
/* Run `redux-run --list` (cmd: NULL = that) and load it. Returns as systems_load_contract. */
int systems_contract_init(const char *cmd);
/* Label from the contract for a folder, or NULL (built-in table or unknown). */
const char *systems_label(const char *name);
/* Accepted extensions from the contract ("gba;zip"), or NULL (built-in table or unknown). */
const char *systems_exts(const char *name);

#endif
