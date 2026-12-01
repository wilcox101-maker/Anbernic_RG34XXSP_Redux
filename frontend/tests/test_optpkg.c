/* Optional packages, frontend side (src/optpkg.c), against a temp run directory. Generic: no package is named. */
#define _POSIX_C_SOURCE 200809L
#include "optpkg.h"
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

int main(void) {
    snprintf(root, sizeof root, "/tmp/redux-optpkg-XXXXXX");
    if (!mkdtemp(root)) { perror("mkdtemp"); return 1; }
    char tsv[128];
    snprintf(tsv, sizeof tsv, "%s/optional-apps.tsv", root);
    optpkg_set_paths(tsv, root);
    optpkg_t p[OPTPKG_MAX];
    expect(optpkg_scan(p, OPTPKG_MAX) == 0, "no state file (public image): nothing offered");

    /* As ReduxOS #32's reduxos-optional-apps writes it, plus states the request side will add. */
    put("optional-apps.tsv",
        "zeta\tavailable\t1 built-in screen(s)\n"
        "alpha\tinstalled\t2 built-in screens\n"
        "mid-1\tfailed\tno space left\n"
        "busy\tinstalling\n"
        "Bad_Name\tavailable\tx\n"
        "weird\tmaybe\tx\n"
        "no-tab-line\n"
        "zeta\tinstalled\tduplicate\n"
        "libfoo+2.0\tavailable\t1 built-in screen(s)\n");
    int n = optpkg_scan(p, OPTPKG_MAX);
    expect(n == 5, "five valid rows (bad name, unknown state, no tab, duplicate skipped)");
    expect(n == 5 && strcmp(p[0].name, "alpha") == 0 && p[0].state == OPT_INSTALLED, "sorted; alpha installed");
    expect(n == 5 && strcmp(p[1].name, "busy") == 0 && p[1].state == OPT_INSTALLING, "installing without a reason");
    expect(n == 5 && strcmp(p[2].name, "libfoo+2.0") == 0 && p[2].state == OPT_AVAILABLE, "Debian names with + and .");
    expect(n == 5 && p[3].state == OPT_FAILED && strcmp(p[3].reason, "no space left") == 0, "failed carries its reason");
    expect(n == 5 && strcmp(p[4].name, "zeta") == 0 && p[4].state == OPT_AVAILABLE, "first zeta row wins");

    expect(optpkg_name_ok("pkg-2") && !optpkg_name_ok("-x") && !optpkg_name_ok("../etc") && !optpkg_name_ok("a..b")
           && !optpkg_name_ok("A") && !optpkg_name_ok("x"), "names: Debian rules; no paths");
    expect(optpkg_request_install("zeta") == -1, "no request dir yet: refused, nothing written");
    char d[128];
    snprintf(d, sizeof d, "%s/request", root); mkdir(d, 0755);
    expect(optpkg_request_install("zeta") == 0, "request written");
    char rq[200];
    snprintf(rq, sizeof rq, "%s/request/install-zeta", root);
    expect(access(rq, F_OK) == 0, "request file is install-<package>");
    expect(optpkg_request_install("../../x") == -1, "a path as a name is refused");

    char cmd[128];
    snprintf(cmd, sizeof cmd, "rm -rf '%s'", root);
    if (system(cmd) != 0) fprintf(stderr, "could not remove %s\n", root);
    printf("%s\n", fails ? "test_optpkg: FAILED" : "test_optpkg: all passed");
    return fails ? 1 : 0;
}
