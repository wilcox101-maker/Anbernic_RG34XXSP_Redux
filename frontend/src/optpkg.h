#ifndef REDUX_OPTPKG_H
#define REDUX_OPTPKG_H

/* Optional packages on ReduxOS (board row REDUXDS-PKG): the frontend side. Generic: it knows no package.
   The image's first-boot hook (ReduxOS #32, docs/optional-apps.md) writes
   /var/lib/reduxos/optional-apps.tsv: "package<TAB>installed|available<TAB>reason" per line.
   The player asks for an install by creating /run/reduxos/request/install-<package>; the root side that
   answers it (and reports installing/failed in the same .tsv) is the image's next step. Never runs apt. */

#include <stddef.h>

#define OPTPKG_MAX 8
#define OPTPKG_NAME_MAX 32

typedef enum { OPT_AVAILABLE, OPT_INSTALLING, OPT_INSTALLED, OPT_FAILED } optpkg_state_t;

typedef struct {
    char name[OPTPKG_NAME_MAX];
    optpkg_state_t state;
    char reason[64];     /* for OPT_FAILED */
} optpkg_t;

/* Tests: the state file (default /var/lib/reduxos/optional-apps.tsv) and run directory (default /run/reduxos). */
void optpkg_set_paths(const char *tsv, const char *run_dir);

/* Read the state file, sorted by name. Returns the count (0..OPTPKG_MAX). */
int optpkg_scan(optpkg_t *out, int max);

/* A valid Debian package name: 2-31 of [a-z0-9+.-], starting with a letter or digit. */
int optpkg_name_ok(const char *name);

/* Ask the root side to install it. 0 = request written, -1 = bad name or not writable. */
int optpkg_request_install(const char *name);

/* 1 if an install request for it is waiting (the request file exists), else 0. */
int optpkg_requested(const char *name);

#endif
