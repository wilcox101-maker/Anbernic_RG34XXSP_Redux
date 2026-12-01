/* Mainline platform (ReduxOS, roadmap S4 / F7): the same platform.h on the mainline kernel.
   Groundwork, desk build only (REDUX_PLATFORM=mainline). Every path comes from the H700 research
   R21 map; none of it has run on an RG34XX-SP yet (device checks K5, K18, K19, K23).

   What differs from platform_stock.c (R21 rows):
   - B1  battery: the power_supply whose `type` is Battery (axp20x-battery), not a fixed name
   - B2  current_now exists but is raw with an unknown ~450 mA offset: reported unknown until K23
   - T1  CPU temperature: the thermal zone whose `type` is cpu-thermal (zone0 is the GPU on mainline)
   - C2  governors: no `interactive`; Engineering writes stay off here until they are re-checked
   - no stock partitions (/mnt/vendor, /mnt/data): profile, update and LED/rumble are not offered
   Input (I1-I6) is in remap_mainline.c; the device reader that uses it comes next. */
#define _POSIX_C_SOURCE 200809L
#include "platform.h"
#include "platform_mainline.h"
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define PSU     "/sys/class/power_supply"
#define THERMAL "/sys/class/thermal"
#define NOT_OFFERED (-1)

static char g_root[256];
static char g_fixed_clock[8];

void platform_mainline_set_root(const char *root) {
    snprintf(g_root, sizeof g_root, "%s", root ? root : "");
    engread_set_root(root);
}

static int read_text(const char *path, char *buf, size_t n) {
    char full[512];
    snprintf(full, sizeof full, "%s%s", g_root, path);
    FILE *f = fopen(full, "r");
    if (!f) return -1;
    size_t got = fread(buf, 1, n - 1, f);
    fclose(f);
    buf[got] = '\0';
    while (got && (buf[got - 1] == '\n' || buf[got - 1] == ' ' || buf[got - 1] == '\r')) buf[--got] = '\0';
    return 0;
}

static long read_long(const char *path, long fallback) {
    char buf[32];
    if (read_text(path, buf, sizeof buf) != 0) return fallback;
    char *end;
    long v = strtol(buf, &end, 10);
    return end == buf ? fallback : v;
}

/* B1: the first power_supply whose type is "Battery" (axp20x-battery on the SP). */
int platform_mainline_battery_dir(char *out, size_t n) {
    char dirpath[512];
    snprintf(dirpath, sizeof dirpath, "%s" PSU, g_root);
    DIR *d = opendir(dirpath);
    if (!d) return -1;
    struct dirent *e;
    char best[256] = "";
    while ((e = readdir(d)) != NULL) {
        if (e->d_name[0] == '.') continue;
        char p[512], type[32];
        snprintf(p, sizeof p, PSU "/%.200s/type", e->d_name);
        if (read_text(p, type, sizeof type) == 0 && strcmp(type, "Battery") == 0
            && (!best[0] || strcmp(e->d_name, best) < 0))   /* stable pick if there are two */
            snprintf(best, sizeof best, "%.200s", e->d_name);
    }
    closedir(d);
    if (!best[0]) return -1;
    snprintf(out, n, PSU "/%s", best);
    return 0;
}

static long batt_long(const char *attr, long fallback) {
    char dir[300], p[400];
    if (platform_mainline_battery_dir(dir, sizeof dir) != 0) return fallback;
    snprintf(p, sizeof p, "%s/%s", dir, attr);
    return read_long(p, fallback);
}

/* T1: the zone whose type is the given name, or -1. */
int platform_mainline_zone(const char *type) {
    for (int i = 0; i < 16; i++) {
        char p[96], t[48];
        snprintf(p, sizeof p, THERMAL "/thermal_zone%d/type", i);
        if (read_text(p, t, sizeof t) != 0) continue;
        if (strcmp(t, type) == 0) return i;
    }
    return -1;
}

int platform_battery_percent(void) { return (int)batt_long("capacity", 0); }
int platform_battery_charging(void) {
    char dir[300], p[400], s[32] = "";
    if (platform_mainline_battery_dir(dir, sizeof dir) != 0) return 0;
    snprintf(p, sizeof p, "%s/status", dir);
    if (read_text(p, s, sizeof s) != 0) return 0;
    return strcmp(s, "Charging") == 0;   /* same strings as stock (R21 B1) */
}
int platform_battery_mv(void) { return (int)(batt_long("voltage_now", 0) / 1000); }
int platform_battery_ma(void) { return 0; }
int platform_battery_ma_known(void) { return 0; }    /* B2: raw value with an unknown offset until K23 */
int platform_battery_temp_known(void) { return 0; }  /* B3: x-powers,no-thermistor */
int platform_wifi_connected(void) { return (int)read_long("/sys/class/net/wlan0/carrier", 0); }

int platform_cpu_temp_c(void) {
    int z = platform_mainline_zone("cpu-thermal");
    if (z < 0) return 0;
    char p[96];
    snprintf(p, sizeof p, THERMAL "/thermal_zone%d/temp", z);
    return (int)(read_long(p, 0) / 1000);
}
int platform_cpu_cur_mhz(int cpu) {
    char p[128];
    snprintf(p, sizeof p, "/sys/devices/system/cpu/cpu%d/cpufreq/scaling_cur_freq", cpu);
    return (int)(read_long(p, 0) / 1000);
}
int platform_cpu_online(int cpu) {
    char p[128];
    snprintf(p, sizeof p, "/sys/devices/system/cpu/cpu%d/online", cpu);
    return (int)read_long(p, 1);   /* cpu0 has no file: online (C3) */
}

int platform_cpu_info(eng_cpu_t *c) { return engread_cpu(c); }              /* same paths (C1) */
int platform_thermal_zones(eng_zone_t *z, int max) { return engread_thermal(z, max); }

/* Not offered on mainline yet: they live on stock partitions or write to the chip. */
int platform_eng_profile_state(void) { return 0; }
int platform_eng_profile_save(void) { return NOT_OFFERED; }
int platform_eng_profile_clear(void) { return NOT_OFFERED; }
int platform_eng_set_governor(const char *gov) { (void)gov; return NOT_OFFERED; }
int platform_eng_set_freq_mhz(int min_mhz, int max_mhz) { (void)min_mhz; (void)max_mhz; return NOT_OFFERED; }
int platform_eng_set_core(int cpu, int on) { (void)cpu; (void)on; return NOT_OFFERED; }

int platform_gpu_info(eng_gpu_t *g) { return engread_gpu(g); }   /* panfrost's devfreq name differs: -1 until mapped */

void platform_battery_extra(eng_batt_t *b) {
    memset(b, 0, sizeof *b);
    b->time_to_empty_s = -1;   /* axp20x-battery has no time_to_* files */
    b->time_to_full_s = -1;
    char dir[300], p[400];
    if (platform_mainline_battery_dir(dir, sizeof dir) == 0) {
        snprintf(p, sizeof p, "%s/health", dir);
        if (read_text(p, b->health, sizeof b->health) != 0) b->health[0] = '\0';
    }
}
void platform_mounts(eng_mount_t *m) { engread_mounts(m); }
int platform_log_tail(int which, char lines[][ENG_LOG_COLS], int max) {
    (void)which; (void)lines; (void)max;
    return 0;   /* journald on ReduxOS: a reader comes with the port */
}
int platform_fsck(const char *dev) { (void)dev; return 8; }
int platform_led_rumble_test(void) { return NOT_OFFERED; }   /* no gpio-leds / pwm-vibrator nodes yet */
void platform_sticks(int out[4]) { for (int i = 0; i < 4; i++) out[i] = 0; }

int platform_build_history(buildhist_entry_t *e, int max) { (void)e; (void)max; return 0; }
int platform_last_good(buildhist_entry_t *out) { (void)out; return -1; }
int platform_update_download(const char *current, char *sha, size_t n) {
    (void)current; (void)sha; (void)n;
    return -1;   /* ReduxOS updates come through its own image path, not Redux's */
}
int platform_update_install(const char *sha, const char *current, const char *how) {
    (void)sha; (void)current; (void)how;
    return NOT_OFFERED;
}
int platform_update_have(const char *sha) { (void)sha; return 0; }
int platform_update_logo_changed(void) { return 0; }
int platform_hot(void) { return 0; }

void platform_clock(char *buf, int buflen) {
    if (g_fixed_clock[0]) { snprintf(buf, buflen, "%s", g_fixed_clock); return; }
    time_t t = time(NULL);
    struct tm tmv;
    if (!localtime_r(&t, &tmv)) { snprintf(buf, buflen, "--:--"); return; }
    snprintf(buf, buflen, "%02d:%02d", tmv.tm_hour, tmv.tm_min);
}
void platform_set_fixed_clock(const char *hhmm) {
    snprintf(g_fixed_clock, sizeof g_fixed_clock, "%.5s", hhmm ? hhmm : "");
}
