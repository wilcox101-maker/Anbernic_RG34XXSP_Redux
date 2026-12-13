#define _POSIX_C_SOURCE 200809L
#include "brightness.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "statedir.h"
#ifdef REDUX_PLATFORM_STOCK
#include <fcntl.h>
#include <sys/ioctl.h>
#define DISP_DEV "/dev/disp"
#define DISP_LCD_SET_BRIGHTNESS 0x102
#endif

#define DISP_MIN 16
#define DISP_MAX 255

#ifdef REDUX_PLATFORM_STOCK
#define BRIGHTNESS_PATH REDUX_STATE_DIR "/brightness"
#define BRIGHTNESS_SYSFS "/sys/class/power_supply/axp2202-battery/brightness"
#elif defined(REDUX_PLATFORM_MAINLINE)
#define BRIGHTNESS_PATH REDUX_STATE_DIR "/brightness"
/* R21 D3: pwm-backlight, 0-255 (panel DTB only). Same 16-255 values as stock's /dev/disp; DISP_MIN
   to re-check under K19 (PWM 25 kHz on mainline, 50 kHz stock). */
#define BACKLIGHT_SYSFS "/sys/class/backlight/backlight/brightness"
#else
#define BRIGHTNESS_PATH "/tmp/redux.brightness"
#endif

static brightness_write_fn g_write;
static const char *g_path;
static int g_level = BRIGHTNESS_DEFAULT;
static int g_last = -1;

void brightness_set_write(brightness_write_fn fn) { g_write = fn; }
void brightness_set_path(const char *path) { g_path = path; }
int brightness_get(void) { return g_level; }
int brightness_last_written(void) { return g_last; }

static const char *path(void) { return g_path ? g_path : BRIGHTNESS_PATH; }

static void save(void) {
#ifdef REDUX_STATE_DIR
    if (!g_path && mkdir(REDUX_STATE_DIR, 0755) != 0 && errno != EEXIST) return;
#endif
    FILE *f = fopen(path(), "w");
    if (!f) return;
    fprintf(f, "%d\n", g_level);
    fclose(f);
}

int brightness_disp_value(int level) {
    if (level < BRIGHTNESS_MIN) level = BRIGHTNESS_MIN;
    if (level > BRIGHTNESS_MAX) level = BRIGHTNESS_MAX;
    return DISP_MIN + (level - BRIGHTNESS_MIN) * (DISP_MAX - DISP_MIN) / (BRIGHTNESS_MAX - BRIGHTNESS_MIN);
}

static int g_dimmed;

static int apply_level(int level) {
    g_last = level;
    if (g_write) return g_write(level);
#ifdef REDUX_PLATFORM_STOCK
    FILE *f = fopen(BRIGHTNESS_SYSFS, "w");   /* stock's stored value; not the backlight */
    if (f) { fprintf(f, "%d\n", level); fclose(f); }
    int fd = open(DISP_DEV, O_RDWR);
    if (fd < 0) return -1;
    unsigned long args[4] = { 0, (unsigned long)brightness_disp_value(level), 0, 0 };
    int rc = ioctl(fd, DISP_LCD_SET_BRIGHTNESS, args);
    close(fd);
    return rc < 0 ? -1 : 0;
#elif defined(REDUX_PLATFORM_MAINLINE)
    FILE *f = fopen(BACKLIGHT_SYSFS, "w");
    if (!f) return -1;
    int ok = fprintf(f, "%d\n", brightness_disp_value(level)) > 0;
    return (fclose(f) == 0 && ok) ? 0 : -1;
#else
    (void)level;
    return -1;   /* a desktop build must not touch sysfs */
#endif
}

int brightness_apply(void) {
    g_dimmed = 0;
    return apply_level(g_level);
}

int brightness_dim_level(int level) {
    int d = level * BRIGHTNESS_DIM_PERCENT / 100;
    return d < BRIGHTNESS_MIN ? BRIGHTNESS_MIN : d;
}

int brightness_dimmed(void) { return g_dimmed; }

void brightness_dim(int on) {
    if (on && !g_dimmed) {
        g_dimmed = 1;
        apply_level(brightness_dim_level(g_level));   /* not saved: the setting stays as it is */
    } else if (!on && g_dimmed) {
        brightness_apply();
    }
}

void brightness_reset(void) {
    remove(path());
    g_level = BRIGHTNESS_DEFAULT;
    brightness_apply();
}

/* The saved level, re-read: on ReduxOS a hotkey (redux-brightness) can change the file while the menu
   runs. Level only; the hardware is already where that tool left it. */
void brightness_reread(void) {
    FILE *f = fopen(path(), "r");
    if (!f) return;
    int n;
    if (fscanf(f, "%d", &n) == 1 && n >= BRIGHTNESS_MIN && n <= BRIGHTNESS_MAX) g_level = n;
    fclose(f);
}

int brightness_step(int dir) {
    brightness_reread();
    int next = g_level + (dir > 0 ? 1 : dir < 0 ? -1 : 0);
    if (next < BRIGHTNESS_MIN) next = BRIGHTNESS_MIN;
    if (next > BRIGHTNESS_MAX) next = BRIGHTNESS_MAX;
    g_level = next;
    save();
    brightness_apply();
    return g_level;
}

void brightness_load(void) {
    FILE *f = fopen(path(), "r");
    if (!f) return;
    int n = g_level;
    if (fscanf(f, "%d", &n) == 1) {
        if (n < BRIGHTNESS_MIN) n = BRIGHTNESS_MIN;
        if (n > BRIGHTNESS_MAX) n = BRIGHTNESS_MAX;
        g_level = n;
    }
    fclose(f);
    brightness_apply();
}
