#ifndef REDUX_OPTPKG_H
#define REDUX_OPTPKG_H

/* Optional packages on ReduxOS (board row REDUXDS-PKG): the frontend side of the contract in ReduxOS
   docs/optional-packages.md. Generic: it knows no package. The image's root side writes
   /run/reduxos/optional/<name>.state; the player asks for an install by creating
   /run/reduxos/request/install-<name>. The frontend never runs apt. */

#include <stddef.h>

#define OPTPKG_MAX 8
#define OPTPKG_NAME_MAX 32

typedef enum { OPT_AVAILABLE, OPT_INSTALLING, OPT_INSTALLED, OPT_FAILED } optpkg_state_t;

typedef struct {
    char name[OPTPKG_NAME_MAX];
    optpkg_state_t state;
    char reason[64];     /* for OPT_FAILED */
} optpkg_t;

/* Tests: the run directory (default /run/reduxos). */
void optpkg_set_root(const char *dir);

/* Read every <name>.state, sorted by name. Returns the count (0..OPTPKG_MAX). */
int optpkg_scan(optpkg_t *out, int max);

/* A valid package name: 1-31 of [a-z0-9-], starting with a letter or digit. */
int optpkg_name_ok(const char *name);

/* Ask the root side to install it. 0 = request written, -1 = bad name or not writable. */
int optpkg_request_install(const char *name);

#endif
