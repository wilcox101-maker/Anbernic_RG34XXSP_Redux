/* See evdev_mainline.h. Rows from the H700 research R21 map:
   I1 devices by name; I2 button codes (remap_mainline.c); I3 D-pad as keys; I4 sticks on
   adc-joystick, centred on each axis's own range; I5 volume keys on their own device; lid is
   SW_LID (EV_SW) on gpio-keys-lid; power key is KEY_POWER on axp20x-pek.
   Power key and lid reuse powerkeys.c (boot-ignore, debounce, quiet after resume). What sleep
   means on ReduxOS is S3 bring-up work: until then they are logged and nothing else happens. */
#define _POSIX_C_SOURCE 200809L
#include "evdev_mainline.h"
#include "remap_mainline.h"
#include "remap_device.h"
#include "powerkeys.h"
#include <fcntl.h>
#include <linux/input.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>

_Static_assert(LB_LEFT < 64 && LB_RIGHT < 64 && LB_A < 64, "logical buttons clash with linux/input.h");

static char g_dir[128] = "/dev/input";
static int real_namer(const char *path, char *buf, size_t n);
static evdev_ml_namer_fn g_namer = real_namer;

static int g_fd[ML_ROLES] = { -1, -1, -1, -1, -1 };
static int g_min[4] = { 0, 0, 0, 0 }, g_max[4] = { 4096, 4096, 4096, 4096 };
static int g_raw[4];          /* centred values for the Engineering Input tab */
static int g_dir_state[4];    /* -1, 0, +1 per stick axis */

void evdev_ml_set_dir(const char *dir) { snprintf(g_dir, sizeof g_dir, "%s", dir ? dir : "/dev/input"); }
void evdev_ml_set_namer(evdev_ml_namer_fn fn) { g_namer = fn ? fn : real_namer; }

static long long now_ms(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (long long)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

static int real_namer(const char *path, char *buf, size_t n) {
    int fd = open(path, O_RDONLY | O_NONBLOCK);
    if (fd < 0) return -1;
    int rc = ioctl(fd, EVIOCGNAME((int)n - 1), buf);
    close(fd);
    if (rc < 0) return -1;
    buf[n - 1] = '\0';
    return 0;
}

int evdev_ml_scan(char paths[ML_ROLES][64]) {
    int found = 0;
    char pad[64] = "";
    for (int r = 0; r < ML_ROLES; r++) paths[r][0] = '\0';
    for (int i = 0; i < 32; i++) {
        char p[160], name[128] = "";
        snprintf(p, sizeof p, "%s/event%d", g_dir, i);
        if (g_namer(p, name, sizeof name) != 0) continue;
        if (strcmp(name, ML_DEV_PAD) == 0) {          /* the merged pad (remap_mainline.h) */
            if (!pad[0]) snprintf(pad, sizeof pad, "%.63s", p);
            continue;
        }
        int role = remap_mainline_device(name);    /* ML_DEV_* order = ML_ROLE_* order */
        if (role < 0 || paths[role][0]) continue;  /* unknown, or a second device of that name */
        snprintf(paths[role], 64, "%.63s", p);
        found++;
    }
    /* The pad wins over its grabbed sources: buttons and sticks both read it (each role takes only
       its own event types in evdev_ml_feed, so two descriptors on one device do not double up). */
    if (pad[0]) {
        if (!paths[ML_ROLE_BUTTONS][0]) found++;
        if (!paths[ML_ROLE_STICKS][0]) found++;
        snprintf(paths[ML_ROLE_BUTTONS], 64, "%s", pad);
        snprintf(paths[ML_ROLE_STICKS], 64, "%s", pad);
    }
    return found;
}

void evdev_ml_set_range(int axis, int min, int max) {
    if (axis < 0 || axis > 3 || max <= min) return;
    g_min[axis] = min;
    g_max[axis] = max;
}

void evdev_ml_reset(void) {
    memset(g_dir_state, 0, sizeof g_dir_state);
    memset(g_raw, 0, sizeof g_raw);
    powerkeys_init(now_ms());
}

int evdev_axis(int i) { return (i >= 0 && i < 4) ? g_raw[i] : 0; }

static int stick_axis(int code) {
    switch (code) {
    case ML_ABS_LEFT_X:  return 0;
    case ML_ABS_LEFT_Y:  return 1;
    case ML_ABS_RIGHT_X: return 2;
    case ML_ABS_RIGHT_Y: return 3;
    default:             return -1;
    }
}

/* Press past 3/8 of the half-range (remap_mainline_axis); release inside 1/4, as stock's
   1500/1000 of 4096. Between the two the direction holds. */
static void feed_stick(int code, int value, void (*cb)(logical_button_t, int)) {
    int a = stick_axis(code);
    if (a < 0) return;
    long half = ((long)g_max[a] - g_min[a]) / 2;
    long d = (long)value - ((long)g_min[a] + g_max[a]) / 2;
    g_raw[a] = half > 0 ? (int)(d * 4096 / half) : 0;
    int dir = g_dir_state[a];
    logical_button_t b = remap_mainline_axis(code, value, g_min[a], g_max[a]);
    if (b != LB_NONE) dir = (b == LB_LEFT || b == LB_UP) ? -1 : 1;
    else if (d > -half / 4 && d < half / 4) dir = 0;
    if (dir == g_dir_state[a]) return;
    int horizontal = (a == 0 || a == 2);
    if (g_dir_state[a] && cb)
        cb(horizontal ? (g_dir_state[a] < 0 ? LB_LEFT : LB_RIGHT) : (g_dir_state[a] < 0 ? LB_UP : LB_DOWN), 0);
    if (dir && cb)
        cb(horizontal ? (dir < 0 ? LB_LEFT : LB_RIGHT) : (dir < 0 ? LB_UP : LB_DOWN), 1);
    g_dir_state[a] = dir;
}

void evdev_ml_feed(int role, int type, int code, int value, void (*cb)(logical_button_t, int)) {
    switch (role) {
    case ML_ROLE_BUTTONS:
    case ML_ROLE_VOLUME:
        if (type != EV_KEY || value == 2) return;   /* auto-repeat would restart the hold-A timer */
        {
            logical_button_t b = remap_mainline_key(code);
            if (b != LB_NONE && cb) cb(b, value);
        }
        return;
    case ML_ROLE_STICKS:
        if (type == EV_ABS) feed_stick(code, value, cb);
        return;
    case ML_ROLE_LID:
        /* SW_LID 1 = closed: the same rules as stock's lid key (powerkeys.c). */
        if (type == EV_SW && code == ML_SW_LID) powerkeys_event(DEV_KEY_LID, value ? 1 : 0, now_ms());
        return;
    case ML_ROLE_POWER:
        if (type == EV_KEY && code == ML_KEY_POWER && powerkeys_event(ML_KEY_POWER, value, now_ms()) == PK_POWER)
            fprintf(stderr, "power key: sleep is not wired on ReduxOS yet (S3)\n");
        return;
    default:
        return;
    }
}

int evdev_open(void) {
    char paths[ML_ROLES][64];
    evdev_ml_reset();
    evdev_ml_scan(paths);
    for (int r = 0; r < ML_ROLES; r++) {
        g_fd[r] = paths[r][0] ? open(paths[r], O_RDONLY | O_NONBLOCK) : -1;
        if (!paths[r][0]) fprintf(stderr, "input: no device for role %d\n", r);
    }
    if (g_fd[ML_ROLE_STICKS] >= 0) {
        static const int codes[4] = { ML_ABS_LEFT_X, ML_ABS_LEFT_Y, ML_ABS_RIGHT_X, ML_ABS_RIGHT_Y };
        for (int a = 0; a < 4; a++) {
            struct input_absinfo ai;
            if (ioctl(g_fd[ML_ROLE_STICKS], EVIOCGABS(codes[a]), &ai) == 0) evdev_ml_set_range(a, ai.minimum, ai.maximum);
        }
    }
    return g_fd[ML_ROLE_BUTTONS] >= 0 ? 0 : -1;
}

void evdev_close(void) {
    for (int r = 0; r < ML_ROLES; r++) {
        if (g_fd[r] >= 0) close(g_fd[r]);
        g_fd[r] = -1;
    }
}

int evdev_wait(int timeout_ms) {
    int lid_ms = powerkeys_wait_ms(now_ms());
    if (lid_ms >= 0 && lid_ms < timeout_ms) timeout_ms = lid_ms;
    struct pollfd p[ML_ROLES];
    int n = 0;
    for (int r = 0; r < ML_ROLES; r++)
        if (g_fd[r] >= 0) { p[n].fd = g_fd[r]; p[n].events = POLLIN; n++; }
    if (n == 0) { struct timespec t = { timeout_ms / 1000, (long)(timeout_ms % 1000) * 1000000L }; nanosleep(&t, NULL); return 0; }
    return poll(p, (nfds_t)n, timeout_ms);
}

int evdev_poll(void (*cb)(logical_button_t btn, int pressed)) {
    if (g_fd[ML_ROLE_BUTTONS] < 0) return -1;
    struct input_event ev;
    for (int r = 0; r < ML_ROLES; r++)
        while (g_fd[r] >= 0 && read(g_fd[r], &ev, sizeof ev) == sizeof ev)
            evdev_ml_feed(r, ev.type, ev.code, ev.value, cb);
    return 0;
}

int evdev_lid_closed(void) { return powerkeys_due(now_ms()) == PK_LID_CLOSED; }

void evdev_auto_sleep(void) {
    /* Stock runs pwr_new.sh auto here. ReduxOS's sleep path is S3 bring-up; until then, log and
       treat it as a resume so the lid/timeout does not fire again at once. */
    fprintf(stderr, "auto sleep: not wired on ReduxOS yet (S3)\n");
    powerkeys_resumed(now_ms());
}
