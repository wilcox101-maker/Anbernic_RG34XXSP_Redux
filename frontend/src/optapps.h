#ifndef REDUX_OPTAPPS_H
#define REDUX_OPTAPPS_H

/* Optional apps in the Apps list (S4, board row REDUXDS-PKG; ReduxOS docs/optional-apps.md).
   One row per package in /var/lib/reduxos/optional-apps.tsv (optpkg). Generic: it names no package.
   A on an "available" or "failed" row asks the root side to install it (optpkg_request_install);
   the frontend never runs apt or dpkg itself. Built only on the mainline platform. */

#include "optpkg.h"

/* Re-read the state file (call when Apps opens). Returns the row count. */
int optapps_rescan(void);
int optapps_count(void);
const char *optapps_name(int i);

/* What a row shows and does. OPTA_REQUESTED: the request file exists but the root side hasn't
   answered yet (no "installing" line in the .tsv). */
typedef enum { OPTA_AVAILABLE, OPTA_REQUESTED, OPTA_INSTALLING, OPTA_INSTALLED, OPTA_FAILED } optapps_state_t;
optapps_state_t optapps_state(int i);

/* Status column text for row i, written into buf. */
void optapps_status(int i, char *buf, int len);

/* A pressed on row i. Returns OPTA_RC_* below. */
#define OPTA_RC_REQUESTED  1    /* install asked for */
#define OPTA_RC_BUSY      -3    /* already requested or installing */
#define OPTA_RC_INSTALLED -4    /* nothing to do */
#define OPTA_RC_ERROR     -1    /* bad row, or the request could not be written */
int optapps_activate(int i);

#endif
