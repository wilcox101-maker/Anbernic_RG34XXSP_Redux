/* See optapps.h. */
#include "optapps.h"
#include <stdio.h>

static optpkg_t pk[OPTPKG_MAX];
static int n_pk;

int optapps_rescan(void) {
    n_pk = optpkg_scan(pk, OPTPKG_MAX);
    return n_pk;
}

int optapps_count(void) { return n_pk; }

static int ok(int i) { return i >= 0 && i < n_pk; }

const char *optapps_name(int i) { return ok(i) ? pk[i].name : ""; }

optapps_state_t optapps_state(int i) {
    if (!ok(i)) return OPTA_AVAILABLE;
    switch (pk[i].state) {
    case OPT_INSTALLED:  return OPTA_INSTALLED;
    case OPT_INSTALLING: return OPTA_INSTALLING;
    case OPT_FAILED:     return optpkg_requested(pk[i].name) ? OPTA_REQUESTED : OPTA_FAILED;
    default:             return optpkg_requested(pk[i].name) ? OPTA_REQUESTED : OPTA_AVAILABLE;
    }
}

void optapps_status(int i, char *buf, int len) {
    if (len <= 0) return;
    if (!ok(i)) { buf[0] = '\0'; return; }
    switch (optapps_state(i)) {
    case OPTA_INSTALLED:  snprintf(buf, (size_t)len, "installed"); break;
    case OPTA_INSTALLING: snprintf(buf, (size_t)len, "installing..."); break;
    case OPTA_REQUESTED:  snprintf(buf, (size_t)len, "install requested"); break;
    case OPTA_FAILED:     snprintf(buf, (size_t)len, "failed: %s (A: retry)", pk[i].reason); break;
    default:              snprintf(buf, (size_t)len, "A: Install %s", pk[i].name); break;
    }
}

int optapps_activate(int i) {
    if (!ok(i)) return OPTA_RC_ERROR;
    switch (optapps_state(i)) {
    case OPTA_INSTALLED:  return OPTA_RC_INSTALLED;
    case OPTA_INSTALLING:
    case OPTA_REQUESTED:  return OPTA_RC_BUSY;
    default:              return optpkg_request_install(pk[i].name) == 0 ? OPTA_RC_REQUESTED : OPTA_RC_ERROR;
    }
}
