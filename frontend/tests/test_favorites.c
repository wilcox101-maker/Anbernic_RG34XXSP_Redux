/* Game Room Favorites store (src/favorites.c) against a temp folder: no device. */
#define _POSIX_C_SOURCE 200809L
#include "favorites.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int fails;
static void expect(int ok, const char *what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what); if (!ok) fails++; }

int main(void) {
    char dir[] = "/tmp/redux-fav-test-XXXXXX";
    if (!mkdtemp(dir)) { perror("mkdtemp"); return 1; }
    char file[300];
    snprintf(file, sizeof file, "%s/favorites", dir);
    favorites_set_path(file);

    expect(favorites_count() == 0, "no file: empty list");
    expect(favorites_toggle("GBA", "/mnt/mmc/Roms/GBA/Pokemon Emerald.gba", NULL, 0) == 1, "X on a game: added");
    expect(favorites_toggle("PORTS", "/mnt/sdcard/Roms/PORTS/Doom.sh", NULL, 1) == 1, "a card script: added");
    expect(favorites_toggle("PORTS", "/mnt/mmc/Roms/PORTS/Cave Story", "nxengine_libretro.so", 0) == 1,
           "a port with its own core: added");
    expect(favorites_count() == 3, "three favorites");
    expect(strcmp(favorites_name(0), "Pokemon Emerald") == 0, "name drops folders and extension");
    expect(strcmp(favorites_name(2), "Cave Story") == 0, "name without an extension stays whole");

    favorites_set_path(file);   /* a fresh Redux process: read back from the file */
    expect(favorites_count() == 3, "survives a restart (the file)");
    expect(strcmp(favorites_key(1), "PORTS") == 0 && favorites_is_script(1) && favorites_core(1) == NULL,
           "script flag kept, no core");
    expect(favorites_core(2) && strcmp(favorites_core(2), "nxengine_libretro.so") == 0 && !favorites_is_script(2),
           "own core kept");
    expect(favorites_find("/mnt/mmc/Roms/GBA/Pokemon Emerald.gba") == 0, "find by path");

    expect(favorites_toggle("GBA", "/mnt/mmc/Roms/GBA/Pokemon Emerald.gba", NULL, 0) == 0, "X again: removed");
    expect(favorites_count() == 2 && favorites_find("/mnt/mmc/Roms/GBA/Pokemon Emerald.gba") < 0, "gone from the list");
    expect(favorites_remove(0) == 0 && favorites_count() == 1 && strcmp(favorites_name(0), "Cave Story") == 0,
           "remove by row (Favorites X)");
    favorites_set_path(file);
    expect(favorites_count() == 1, "removals are saved");

    expect(favorites_toggle("GBA", "relative/path.gba", NULL, 0) == -1 && favorites_count() == 1,
           "a path that is not absolute is refused");
    expect(favorites_toggle("GBA", "/mnt/mmc/Roms/GBA/bad\tname.gba", NULL, 0) == -1, "a tab in the path is refused");

    /* A hand-edited file: bad lines and duplicates are skipped. */
    FILE *f = fopen(file, "w");
    fputs("GBA\t0\t-\t/a/x.gba\nbroken line\nGBA\t0\t-\t/a/x.gba\nSNES\t0\t-\tnot/absolute.sfc\nSNES\t0\t-\t/b/y.sfc\n", f);
    fclose(f);
    favorites_set_path(file);
    expect(favorites_count() == 2, "bad and duplicate lines skipped");

    char bad[320];
    snprintf(bad, sizeof bad, "%s/missing-dir/favorites", dir);
    favorites_set_path(bad);
    expect(favorites_toggle("GBA", "/a/z.gba", NULL, 0) == -1 && favorites_count() == 0,
           "unwritable file: -1 and nothing changed");

    favorites_set_path(file);
    for (int i = favorites_count(); i < FAVORITES_MAX; i++) {
        char p[64];
        snprintf(p, sizeof p, "/r/g%03d.gba", i);
        favorites_toggle("GBA", p, NULL, 0);
    }
    expect(favorites_count() == FAVORITES_MAX, "fills to the limit");
    expect(favorites_toggle("GBA", "/r/one-more.gba", NULL, 0) == -2, "full: -2");

    remove(file);
    rmdir(dir);
    printf("%s\n", fails ? "test_favorites: FAILED" : "test_favorites: all passed");
    return fails ? 1 : 0;
}
