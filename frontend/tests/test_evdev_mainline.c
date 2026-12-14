/* ReduxOS input reader (src/evdev_mainline.c) and the mainline volume/brightness values, built with
   REDUX_PLATFORM_MAINLINE. Fake device names and events: no device, no kernel. H700 R21 rows. */
#define _POSIX_C_SOURCE 200809L
#include "evdev_mainline.h"
#include "remap_mainline.h"
#include "volume.h"
#include "brightness.h"
#include <linux/input.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

static int fails;
static void expect(int ok, const char *what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what); if (!ok) fails++; }

/* Probe order on the device is not stable (R21 I1): put them in a shuffled order. */
static int fake_namer(const char *path, char *buf, size_t n) {
    static const char *const names[] = { "axp20x-pek", "adc-joystick", "gpio-keys-lid", "sun4i-codec Headphone Jack",
                                         "gpio-keys-gamepad", "gpio-keys-volume", "gpio-keys-gamepad" };
    const char *num = strstr(path, "event");
    if (!num) return -1;
    int i = num[5] - '0';
    if (i < 0 || i >= (int)(sizeof names / sizeof names[0]) || num[6]) return -1;
    snprintf(buf, n, "%s", names[i]);
    return 0;
}

/* ReduxOS with udevmon: the merged pad appears after its grabbed sources. */
static int fake_namer_pad(const char *path, char *buf, size_t n) {
    static const char *const names[] = { "gpio-keys-gamepad", "gpio-keys-volume", "gpio-keys-lid", "adc-joystick",
                                         "sun4i-codec Headphone Jack", "axp20x-pek", "ReduxOS Gamepad" };
    const char *num = strstr(path, "event");
    if (!num) return -1;
    int i = num[5] - '0';
    if (i < 0 || i >= (int)(sizeof names / sizeof names[0]) || num[6]) return -1;
    snprintf(buf, n, "%s", names[i]);
    return 0;
}
static int fake_namer_padonly(const char *path, char *buf, size_t n) {
    const char *num = strstr(path, "event");
    if (!num || num[5] != '3' || num[6]) return -1;
    snprintf(buf, n, "%s", "ReduxOS Gamepad");
    return 0;
}

static logical_button_t got_btn[16];
static int got_pressed[16], got_n;
static void cb(logical_button_t b, int pressed) {
    if (got_n < 16) { got_btn[got_n] = b; got_pressed[got_n] = pressed; got_n++; }
}
static int saw(logical_button_t b, int pressed) {
    for (int i = 0; i < got_n; i++) if (got_btn[i] == b && got_pressed[i] == pressed) return 1;
    return 0;
}

static const char *g_cmd;
static int fake_run(const char *c) { g_cmd = c; return 0; }

static void sleep_ms(int ms) { struct timespec t = { ms / 1000, (long)(ms % 1000) * 1000000L }; nanosleep(&t, NULL); }

int main(void) {
    char paths[ML_ROLES][64];
    evdev_ml_set_dir("/fake/input");
    evdev_ml_set_namer(fake_namer);
    expect(evdev_ml_scan(paths) == ML_ROLES, "all five devices found by name");
    expect(strcmp(paths[ML_ROLE_BUTTONS], "/fake/input/event4") == 0, "buttons = gpio-keys-gamepad wherever it probed");
    expect(strcmp(paths[ML_ROLE_STICKS], "/fake/input/event1") == 0 && strcmp(paths[ML_ROLE_POWER], "/fake/input/event0") == 0,
           "sticks and power key by name");
    expect(strcmp(paths[ML_ROLE_VOLUME], "/fake/input/event5") == 0 && strcmp(paths[ML_ROLE_LID], "/fake/input/event2") == 0,
           "volume keys and lid by name");

    evdev_ml_set_namer(fake_namer_pad);
    expect(evdev_ml_scan(paths) == ML_ROLES, "with the merged pad: still five roles");
    expect(strcmp(paths[ML_ROLE_BUTTONS], "/fake/input/event6") == 0 && strcmp(paths[ML_ROLE_STICKS], "/fake/input/event6") == 0,
           "merged ReduxOS Gamepad wins over its grabbed sources for buttons and sticks");
    expect(strcmp(paths[ML_ROLE_VOLUME], "/fake/input/event1") == 0 && strcmp(paths[ML_ROLE_POWER], "/fake/input/event5") == 0,
           "volume and power keys unchanged with the pad");
    evdev_ml_set_namer(fake_namer_padonly);
    expect(evdev_ml_scan(paths) == 2 && strcmp(paths[ML_ROLE_BUTTONS], "/fake/input/event3") == 0,
           "pad alone counts as buttons + sticks");
    evdev_ml_set_namer(fake_namer);

    evdev_ml_reset();
    got_n = 0;
    evdev_ml_feed(ML_ROLE_BUTTONS, EV_KEY, 305, 1, cb);
    evdev_ml_feed(ML_ROLE_BUTTONS, EV_KEY, 305, 2, cb);
    evdev_ml_feed(ML_ROLE_BUTTONS, EV_KEY, 305, 0, cb);
    expect(got_n == 2 && saw(LB_A, 1) && saw(LB_A, 0), "305 = A press and release; auto-repeat dropped");
    got_n = 0;
    evdev_ml_feed(ML_ROLE_BUTTONS, EV_KEY, 0x221, 1, cb);
    evdev_ml_feed(ML_ROLE_VOLUME, EV_KEY, 115, 1, cb);
    evdev_ml_feed(ML_ROLE_BUTTONS, EV_ABS, ABS_HAT0X, 1, cb);
    expect(got_n == 2 && saw(LB_DOWN, 1) && saw(LB_VOL_UP, 1), "D-pad key and volume key; no hat on mainline");

    /* Sticks: centred on each axis's own range, press at 3/8 of the half-range, release inside 1/4. */
    evdev_ml_set_range(0, 0, 4096);
    got_n = 0;
    evdev_ml_feed(ML_ROLE_STICKS, EV_ABS, ML_ABS_LEFT_X, 2048, cb);
    evdev_ml_feed(ML_ROLE_STICKS, EV_ABS, ML_ABS_LEFT_X, 2048 + 600, cb);
    expect(got_n == 0, "inside the press threshold: nothing");
    evdev_ml_feed(ML_ROLE_STICKS, EV_ABS, ML_ABS_LEFT_X, 3900, cb);
    expect(got_n == 1 && saw(LB_RIGHT, 1), "left stick right: Right pressed");
    expect(evdev_axis(0) > 3000, "Input tab value is centred and scaled");
    evdev_ml_feed(ML_ROLE_STICKS, EV_ABS, ML_ABS_LEFT_X, 2048 + 600, cb);
    expect(got_n == 1, "between release and press: still held (hysteresis)");
    evdev_ml_feed(ML_ROLE_STICKS, EV_ABS, ML_ABS_LEFT_X, 2048, cb);
    expect(got_n == 2 && saw(LB_RIGHT, 0), "back to centre: released");
    evdev_ml_feed(ML_ROLE_STICKS, EV_ABS, ML_ABS_LEFT_X, 3900, cb);
    evdev_ml_feed(ML_ROLE_STICKS, EV_ABS, ML_ABS_LEFT_X, 100, cb);
    expect(got_n == 5 && got_btn[3] == LB_RIGHT && got_pressed[3] == 0 && got_btn[4] == LB_LEFT && got_pressed[4] == 1,
           "right to left in one move: Right released, then Left pressed");
    evdev_ml_set_range(3, 200, 3800);   /* a range that is not 0..4096 */
    got_n = 0;
    evdev_ml_feed(ML_ROLE_STICKS, EV_ABS, ML_ABS_RIGHT_Y, 250, cb);
    expect(got_n == 1 && saw(LB_UP, 1), "right stick up on its own range");

    /* Lid: SW_LID through stock's rules (boot-ignore, debounce). */
    evdev_ml_reset();
    evdev_ml_feed(ML_ROLE_LID, EV_SW, ML_SW_LID, 1, cb);
    sleep_ms(400);
    expect(!evdev_lid_closed(), "closed in the first seconds after start: ignored (stuck sensor)");
    evdev_ml_feed(ML_ROLE_LID, EV_SW, ML_SW_LID, 0, cb);

    /* Volume and brightness on mainline (R21 A1/A2, D3). */
    volume_set_path("/tmp/redux-ml-volume-test");
    volume_set_run(fake_run);
    volume_apply();   /* no saved file: the default, full */
    expect(g_cmd && strcmp(g_cmd, "amixer -q -c Codec sset 'Line Out' 100%") == 0, "volume: card by id, 'Line Out', percent");
    volume_step(-1);
    expect(strcmp(volume_last_command(), "amixer -q -c Codec sset 'Line Out' 96%") == 0, "one step down = 30/31");
    volume_reset();
    remove("/tmp/redux-ml-volume-test");
    expect(brightness_disp_value(BRIGHTNESS_MIN) == 16 && brightness_disp_value(BRIGHTNESS_MAX) == 255,
           "backlight values 16-255, as stock (K19 to re-check the floor)");

    printf("%s\n", fails ? "test_evdev_mainline: FAILED" : "test_evdev_mainline: all passed");
    return fails ? 1 : 0;
}
