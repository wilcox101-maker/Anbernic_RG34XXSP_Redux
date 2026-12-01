/* Optional packages as Apps rows (src/optapps.c over src/optpkg.c), against a temp state file and
   run directory. Generic: no real package is named. */
#define _POSIX_C_SOURCE 200809L
#include "optapps.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int fails;
static void expect(int ok, const char *what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what); if (!ok) fails++; }
static char root[64];
static void put(const char *rel, const char *text) {
    char p[256];
    snprintf(p, sizeof p, "%s/%s", root, rel);
    FILE *f = fopen(p, "w");
    if (f) { fputs(text, f); fclose(f); }
}
static int exists(const char *rel) {
    char p[256];
    struct stat st;
    snprintf(p, sizeof p, "%s/%s", root, rel);
    return stat(p, &st) == 0;
}
static int row_of(const char *name) {
    for (int i = 0; i < optapps_count(); i++) if (strcmp(optapps_name(i), name) == 0) return i;
    return -1;
}
static const char *status(int i) {
    static char b[64];
    optapps_status(i, b, (int)sizeof b);
    return b;
}

int main(void) {
    snprintf(root, sizeof root, "/tmp/redux-optapps-XXXXXX");
    if (!mkdtemp(root)) { perror("mkdtemp"); return 1; }
    char tsv[128], req[128];
    snprintf(tsv, sizeof tsv, "%s/optional-apps.tsv", root);
    snprintf(req, sizeof req, "%s/request", root);
    if (mkdir(req, 0755) != 0) { perror("mkdir"); return 1; }
    optpkg_set_paths(tsv, root);

    expect(optapps_rescan() == 0 && optapps_count() == 0, "public image (no state file): no rows");
    expect(optapps_activate(0) == OPTA_RC_ERROR, "A on a missing row: error, nothing written");

    put("optional-apps.tsv",
        "pkg-a\tavailable\t1 built-in screen(s)\n"
        "pkg-b\tinstalled\t2 built-in screens\n"
        "pkg-c\tinstalling\n"
        "pkg-d\tfailed\tno space left\n");
    expect(optapps_rescan() == 4, "four rows from the state file");
    int a = row_of("pkg-a"), b = row_of("pkg-b"), c = row_of("pkg-c"), d = row_of("pkg-d");
    expect(a >= 0 && b >= 0 && c >= 0 && d >= 0, "every package has a row");

    expect(optapps_state(a) == OPTA_AVAILABLE && strcmp(status(a), "A: Install pkg-a") == 0, "available: \"A: Install <name>\"");
    expect(optapps_state(b) == OPTA_INSTALLED && strcmp(status(b), "installed") == 0, "installed");
    expect(optapps_state(c) == OPTA_INSTALLING && strcmp(status(c), "installing...") == 0, "installing");
    expect(optapps_state(d) == OPTA_FAILED && strcmp(status(d), "failed: no space left (A: retry)") == 0, "failed shows the reason and retry");

    expect(optapps_activate(b) == OPTA_RC_INSTALLED && !exists("request/install-pkg-b"), "A on installed: nothing requested");
    expect(optapps_activate(c) == OPTA_RC_BUSY && !exists("request/install-pkg-c"), "A while installing: nothing requested");

    expect(optapps_activate(a) == OPTA_RC_REQUESTED && exists("request/install-pkg-a"), "A on available writes the request file");
    expect(optapps_state(a) == OPTA_REQUESTED && strcmp(status(a), "install requested") == 0, "then the row shows the request");
    expect(optapps_activate(a) == OPTA_RC_BUSY, "a second A doesn't ask again");

    expect(optapps_activate(d) == OPTA_RC_REQUESTED && exists("request/install-pkg-d"), "A on failed retries (request written)");
    expect(optapps_state(d) == OPTA_REQUESTED, "retry shows as requested until the root side answers");

    /* The root side answers: removes the request and reports the result. */
    char p[256];
    snprintf(p, sizeof p, "%s/request/install-pkg-a", root); unlink(p);
    snprintf(p, sizeof p, "%s/request/install-pkg-d", root); unlink(p);
    put("optional-apps.tsv", "pkg-a\tinstalled\tby request\npkg-d\tfailed\tdownload error\n");
    expect(optapps_rescan() == 2, "rescan picks up the root side's answer");
    expect(optapps_state(row_of("pkg-a")) == OPTA_INSTALLED, "requested package now installed");
    expect(optapps_state(row_of("pkg-d")) == OPTA_FAILED && strstr(status(row_of("pkg-d")), "download error") != NULL, "failed again, new reason");

    /* Request directory not writable (no /run/reduxos/request): an error, not a crash. */
    rmdir(req);
    expect(optapps_activate(row_of("pkg-d")) == OPTA_RC_ERROR, "no request directory: error");

    char small[8];
    optapps_status(row_of("pkg-a"), small, (int)sizeof small);
    expect(strlen(small) == 7, "status text is cut to the buffer");

    unlink(tsv);
    rmdir(root);
    printf("%s\n", fails ? "FAILED" : "all passed");
    return fails ? 1 : 0;
}
