#define _POSIX_C_SOURCE 200809L
#include "brightness.h"
#include <stdio.h>
#include <unistd.h>

static int checks, fails;
static void check(int cond, const char *msg) {
    checks++;
    if (!cond) { printf("FAIL: %s\n", msg); fails++; }
}

static int calls;
static int last_written;
static int hook(int level) { calls++; last_written = level; return 0; }

int main(void) {
    brightness_set_write(hook);
    brightness_set_path("/tmp/redux-brightness-test");
    unlink("/tmp/redux-brightness-test");

    check(brightness_get() == BRIGHTNESS_DEFAULT, "default is 5");
    check(brightness_disp_value(1) == 16, "level 1 is backlight 16, never dark");
    check(brightness_disp_value(20) == 255, "level 20 is backlight 255");
    check(brightness_disp_value(0) == 16 && brightness_disp_value(99) == 255, "out-of-range levels clamp");
    {
        int prev = 0, up = 1;
        for (int l = 1; l <= 20; l++) { int v = brightness_disp_value(l); if (v <= prev) up = 0; prev = v; }
        check(up, "each level is brighter than the one before");
    }
    brightness_step(+1);
    check(brightness_get() == 6, "step up from default");
    check(calls == 1, "step applies");
    check(last_written == 6, "wrote 6");

    for (int i = 0; i < 30; i++) brightness_step(+1);
    check(brightness_get() == BRIGHTNESS_MAX, "step up clamps at 20");
    check(last_written == BRIGHTNESS_MAX, "max write is 20");

    for (int i = 0; i < 40; i++) brightness_step(-1);
    check(brightness_get() == BRIGHTNESS_MIN, "step down clamps at 1");
    check(last_written == BRIGHTNESS_MIN, "min write is 1, never 0");

    brightness_step(+1);
    check(brightness_get() == 2, "step up from 1 is 2");

    /* reload from the saved file */
    brightness_set_write(NULL);
    brightness_load();
    brightness_set_write(hook);
    check(brightness_get() == 2, "load reads the saved level");
    brightness_apply();
    check(brightness_last_written() == 2, "apply uses the loaded level");

    /* idle dimming (F4 step 3) */
    while (brightness_get() < 10) brightness_step(+1);
    brightness_dim(1);
    check(brightness_dimmed() && last_written == 3, "dim: level 10 shows as 3 (30 %)");
    int before = calls;
    brightness_dim(1);
    check(calls == before, "dim twice writes once");
    check(brightness_get() == 10, "dim does not change the saved level");
    brightness_dim(0);
    check(!brightness_dimmed() && last_written == 10, "undim restores level 10");
    check(brightness_dim_level(1) == 1 && brightness_dim_level(2) == 1, "dim never below 1");
    brightness_dim(1);
    brightness_step(+1);
    check(!brightness_dimmed() && last_written == 11, "a brightness step undims");

    /* ReduxOS: the hotkey tool writes the file while the menu runs; a step starts from the file. */
    { FILE *f = fopen("/tmp/redux-brightness-test", "w"); fputs("5\n", f); fclose(f); }
    brightness_step(+1);
    check(brightness_get() == 6, "a step re-reads the level another tool saved");
    { FILE *f = fopen("/tmp/redux-brightness-test", "w"); fputs("99\n", f); fclose(f); }
    brightness_reread();
    check(brightness_get() == 6, "an out-of-range file is ignored");

    unlink("/tmp/redux-brightness-test");
    printf("%d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
