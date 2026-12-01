/* Mainline platform + input map (R21) against a fixture sysfs tree: no device, no kernel. */
#define _POSIX_C_SOURCE 200809L
#include "platform.h"
#include "platform_mainline.h"
#include "remap_mainline.h"
#include "remap_device.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int fails;
static void expect(int ok, const char *what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what); if (!ok) fails++; }

static char root[64];

static void put(const char *rel, const char *text) {
    char p[512], dir[512];
    snprintf(p, sizeof p, "%s%s", root, rel);
    snprintf(dir, sizeof dir, "%s", p);
    for (char *s = dir + strlen(root) + 1; (s = strchr(s, '/')) != NULL; s++) {
        *s = '\0'; mkdir(dir, 0755); *s = '/';
    }
    FILE *f = fopen(p, "w");
    if (f) { fputs(text, f); fclose(f); }
}

int main(void) {
    snprintf(root, sizeof root, "/tmp/redux-ml-XXXXXX");
    if (!mkdtemp(root)) { perror("mkdtemp"); return 1; }
    platform_mainline_set_root(root);

    /* Nothing there yet: safe defaults. */
    char dir[300];
    expect(platform_mainline_battery_dir(dir, sizeof dir) != 0 && platform_battery_percent() == 0
           && !platform_battery_charging(), "no power_supply: 0 %, not charging");
    expect(platform_cpu_temp_c() == 0, "no thermal zones: 0");

    /* R21 B1: the charger comes first by name, the battery is found by type. */
    put("/sys/class/power_supply/axp20x-ac/type", "Mains\n");
    put("/sys/class/power_supply/axp20x-battery/type", "Battery\n");
    put("/sys/class/power_supply/axp20x-battery/capacity", "87\n");
    put("/sys/class/power_supply/axp20x-battery/status", "Charging\n");
    put("/sys/class/power_supply/axp20x-battery/voltage_now", "3987000\n");
    put("/sys/class/power_supply/axp20x-battery/current_now", "-450000\n");
    put("/sys/class/power_supply/axp20x-battery/health", "Good\n");
    expect(platform_mainline_battery_dir(dir, sizeof dir) == 0
           && strcmp(dir, "/sys/class/power_supply/axp20x-battery") == 0, "battery found by type");
    expect(platform_battery_percent() == 87 && platform_battery_charging() && platform_battery_mv() == 3987,
           "capacity, status, voltage read from it");
    expect(!platform_battery_ma_known() && platform_battery_ma() == 0, "current stays unknown (B2, until K23)");
    put("/sys/class/power_supply/axp20x-battery/status", "Not charging\n");
    expect(!platform_battery_charging(), "'Not charging' is not charging");
    eng_batt_t b;
    platform_battery_extra(&b);
    expect(strcmp(b.health, "Good") == 0 && b.time_to_empty_s == -1, "health read; no time-to-empty");

    /* R21 T1: zone0 is the GPU on mainline; the CPU zone is found by type. */
    put("/sys/class/thermal/thermal_zone0/type", "gpu-thermal\n");
    put("/sys/class/thermal/thermal_zone0/temp", "41000\n");
    put("/sys/class/thermal/thermal_zone1/type", "ve-thermal\n");
    put("/sys/class/thermal/thermal_zone2/type", "cpu-thermal\n");
    put("/sys/class/thermal/thermal_zone2/temp", "48500\n");
    expect(platform_mainline_zone("cpu-thermal") == 2 && platform_cpu_temp_c() == 48, "CPU temperature from cpu-thermal, not zone0");

    put("/sys/devices/system/cpu/cpu1/cpufreq/scaling_cur_freq", "1008000\n");
    put("/sys/devices/system/cpu/cpu1/online", "0\n");
    expect(platform_cpu_cur_mhz(1) == 1008 && platform_cpu_online(1) == 0 && platform_cpu_online(0) == 1,
           "cpufreq and online (cpu0 has no file: online)");
    put("/sys/class/net/wlan0/carrier", "1\n");
    expect(platform_wifi_connected() == 1, "wlan0 carrier");

    expect(platform_eng_set_governor("schedutil") < 0 && platform_eng_profile_save() < 0
           && platform_update_install("abc", "def", "x") < 0, "chip writes, profile and update not offered yet");
    platform_set_fixed_clock("12:34");
    char clk[8];
    platform_clock(clk, sizeof clk);
    expect(strcmp(clk, "12:34") == 0, "fixed clock for tests");

    /* R21 I1: devices by name. */
    expect(remap_mainline_device("gpio-keys-gamepad") == 0 && remap_mainline_device("axp20x-pek") == 4
           && remap_mainline_device("ANBERNIC-keys") == -1, "the five devices by name; stock names unknown");

    /* R21 I2: same numbers, different buttons. Each row checks mainline against stock. */
    static const struct { int code; logical_button_t ml; const char *what; } rows[] = {
        { 304, LB_B, "304 BTN_SOUTH = B (stock: A)" },   { 305, LB_A, "305 BTN_EAST = A (stock: B)" },
        { 307, LB_X, "307 BTN_NORTH = X" },              { 308, LB_Y, "308 BTN_WEST = Y (stock: L1)" },
        { 310, LB_L1, "310 BTN_TL = L1 (stock: Select)" }, { 311, LB_R1, "311 BTN_TR = R1 (stock: Start)" },
        { 312, LB_L2, "312 BTN_TL2 = L2 (stock: Menu)" },  { 313, LB_R2, "313 BTN_TR2 = R2" },
        { 314, LB_SELECT, "314 BTN_SELECT = Select (stock: L2)" }, { 315, LB_START, "315 BTN_START = Start" },
        { 316, LB_MENU, "316 BTN_MODE = Menu" }, { 317, LB_L3, "317 BTN_THUMBL = L3" }, { 318, LB_R3, "318 BTN_THUMBR = R3" },
        { 0x220, LB_UP, "D-pad up is a key (I3)" }, { 0x223, LB_RIGHT, "D-pad right" },
        { 115, LB_VOL_UP, "volume up (I5)" }, { 306, LB_NONE, "306 BTN_C: not on mainline" },
    };
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++)
        expect(remap_mainline_key(rows[i].code) == rows[i].ml, rows[i].what);
    expect(remap_device_key(304) != remap_mainline_key(304) && remap_device_key(310) != remap_mainline_key(310),
           "the stock table would be silently wrong on mainline");

    /* R21 I4: sticks centred on the axis's own range (raw ADC 0..4096). */
    expect(remap_mainline_axis(ML_ABS_LEFT_X, 2048, 0, 4096) == LB_NONE, "centre: nothing");
    expect(remap_mainline_axis(ML_ABS_LEFT_X, 2048 + 700, 0, 4096) == LB_NONE, "inside the dead zone");
    expect(remap_mainline_axis(ML_ABS_LEFT_X, 4000, 0, 4096) == LB_RIGHT, "left stick right");
    expect(remap_mainline_axis(ML_ABS_RIGHT_Y, 100, 0, 4096) == LB_UP, "right stick up");
    expect(remap_mainline_axis(2 /* ABS_Z */, 4000, 0, 4096) == LB_NONE, "stock axis code: nothing");
    expect(remap_mainline_axis(ML_ABS_LEFT_X, 5, 10, 10) == LB_NONE, "empty range: nothing");

    char cmd[128];
    snprintf(cmd, sizeof cmd, "rm -rf '%s'", root);
    if (system(cmd) != 0) fprintf(stderr, "could not remove %s\n", root);
    printf("%s\n", fails ? "test_platform_mainline: FAILED" : "test_platform_mainline: all passed");
    return fails ? 1 : 0;
}
