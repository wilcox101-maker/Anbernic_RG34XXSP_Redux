#include "platform.h"
#include <stdio.h>
#include <string.h>
#include <time.h>

/* Desktop fakes: the same numbers the F0 mock-ups show. */
int platform_battery_percent(void)    { return 87; }
int platform_battery_charging(void)   { return 1; }
int platform_battery_mv(void)         { return 3920; }
int platform_battery_ma(void)         { return -420; }
int platform_battery_ma_known(void)   { return 1; }
int platform_battery_temp_known(void) { return 0; }
int platform_wifi_connected(void)     { return 1; }
int platform_cpu_temp_c(void)         { return 54; }
int platform_cpu_cur_mhz(int cpu)     { (void)cpu; return 1008; }
static int fake_online[4] = { 1, 1, 1, 1 };
int platform_cpu_online(int cpu)      { return cpu >= 0 && cpu < 4 ? fake_online[cpu] : 0; }

/* Engineering fakes: the CPU mock-up's values (docs/ui-spec.md mock-up 4). */
static const int fake_opps[] = { 480, 720, 936, 1008, 1104, 1200, 1320, 1416, 1512 };   /* the owner's unit */
static const char *fake_govs[] = { "interactive", "conservative", "ondemand", "userspace",
                                   "powersave", "performance", "schedutil" };
static char fake_gov[ENG_NAME] = "schedutil";
static int fake_min = 480, fake_max = 1512;

int platform_cpu_info(eng_cpu_t *c) {
    memset(c, 0, sizeof *c);
    snprintf(c->governor, sizeof c->governor, "%s", fake_gov);
    c->min_mhz = fake_min;
    c->max_mhz = fake_max;
    c->n_opps = (int)(sizeof fake_opps / sizeof fake_opps[0]);
    memcpy(c->opps_mhz, fake_opps, sizeof fake_opps);
    c->n_govs = (int)(sizeof fake_govs / sizeof fake_govs[0]);
    for (int i = 0; i < c->n_govs; i++) snprintf(c->govs[i], ENG_NAME, "%s", fake_govs[i]);
    return 0;
}

static int fake_listed(int mhz) {
    for (size_t i = 0; i < sizeof fake_opps / sizeof fake_opps[0]; i++) if (fake_opps[i] == mhz) return 1;
    return 0;
}
int platform_eng_set_governor(const char *gov) {
    for (size_t i = 0; i < sizeof fake_govs / sizeof fake_govs[0]; i++)
        if (gov && strcmp(gov, fake_govs[i]) == 0) { snprintf(fake_gov, sizeof fake_gov, "%s", gov); return 0; }
    return -1;
}
int platform_eng_set_freq_mhz(int min_mhz, int max_mhz) {
    if (min_mhz > max_mhz || !fake_listed(min_mhz) || !fake_listed(max_mhz)) return -1;
    fake_min = min_mhz; fake_max = max_mhz;
    return 0;
}
int platform_eng_set_core(int cpu, int on) {
    if (cpu < 1 || cpu > 3) return -1;
    fake_online[cpu] = on ? 1 : 0;
    return 0;
}

int platform_thermal_zones(eng_zone_t *z, int max) {
    static const struct { const char *type; int x10; } fake[] = {
        { "cpu_thermal_zone", 540 }, { "gpu_thermal_zone", 520 },
        { "ve_thermal_zone", 510 }, { "ddr_thermal_zone", 500 },
    };
    int n = 0;
    for (int i = 0; i < (int)(sizeof fake / sizeof fake[0]) && n < max; i++, n++) {
        memset(&z[n], 0, sizeof z[n]);
        snprintf(z[n].type, sizeof z[n].type, "%s", fake[i].type);
        z[n].temp_x10 = fake[i].x10;
        z[n].n_trips = 2;
        snprintf(z[n].trips[0].type, sizeof z[n].trips[0].type, "passive");
        z[n].trips[0].temp_x10 = 850;
        snprintf(z[n].trips[1].type, sizeof z[n].trips[1].type, "critical");
        z[n].trips[1].temp_x10 = 1100;
    }
    return n;
}

static int fake_profile;
int platform_eng_profile_state(void) { return fake_profile; }
int platform_eng_profile_save(void)  { fake_profile = 1; return 0; }
int platform_eng_profile_clear(void) { fake_profile = 0; return 0; }

int platform_hot(void) { return 0; }
static const buildhist_entry_t fake_hist[] = {
    { "070427e", "2026-11-17 10:11", 1, "manual" }, { "2917a5c", "2026-11-17 09:40", 1, "manual" },
};
int platform_build_history(buildhist_entry_t *e, int max) {
    int n = 0;
    for (; n < max && n < (int)(sizeof fake_hist / sizeof fake_hist[0]); n++) e[n] = fake_hist[n];
    return n;
}
int platform_last_good(buildhist_entry_t *out) { *out = fake_hist[0]; return 0; }
static int fake_installed;
int platform_update_download(const char *current, char *sha, size_t n) {
    snprintf(sha, n, "abc1234");
    return (current && strcmp(current, "abc1234") == 0) ? 1 : 0;
}
int platform_update_have(const char *sha) {
    return sha && (!strcmp(sha, "abc1234") || !strcmp(sha, "070427e") || !strcmp(sha, "2917a5c"));
}
int platform_update_logo_changed(void) { return 0; }
int platform_update_install(const char *sha, const char *current, const char *how) {
    (void)current; (void)how;
    fake_installed = platform_update_have(sha);
    return fake_installed ? 0 : -1;
}
void platform_sticks(int out[4]) { out[0] = 120; out[1] = -4096; out[2] = 0; out[3] = 2048; }
int platform_led_rumble_test(void) { return 0; }
int platform_fsck(const char *dev) { (void)dev; return 0; }

/* F5 step 5 fakes: the owner's unit (hw-result 2026-11-16). */
int platform_gpu_info(eng_gpu_t *g) {
    static const int f[] = { 420, 456, 504, 552, 600, 648 };
    memset(g, 0, sizeof *g);
    g->present = 1;
    snprintf(g->governor, sizeof g->governor, "simple_ondemand");
    g->cur_mhz = 420; g->min_mhz = 0; g->max_mhz = 0;
    g->n_freqs = (int)(sizeof f / sizeof f[0]);
    memcpy(g->freqs_mhz, f, sizeof f);
    return 0;
}
void platform_battery_extra(eng_batt_t *b) {
    b->time_to_empty_s = 15120; b->time_to_full_s = 3600;
    snprintf(b->health, sizeof b->health, "Good");
}
void platform_mounts(eng_mount_t *m) {
    static const struct { const char *mnt, *dev, *fs; int ro; long long size, free; } f[ENG_MAX_MOUNTS] = {
        { "/", "/dev/mmcblk0p5", "ext4", 0, 6900, 3100 }, { "/mnt/vendor", "/dev/mmcblk0p6", "ext4", 0, 3900, 3600 },
        { "/mnt/data", "/dev/mmcblk0p7", "ext4", 0, 2400, 2300 }, { "/mnt/mmc", "/dev/mmcblk0p1", "vfat", 0, 45000, 12000 },
        { "/mnt/sdcard", "/dev/mmcblk1p1", "vfat", 0, 119000, 40000 },
    };
    for (int i = 0; i < ENG_MAX_MOUNTS; i++) {
        memset(&m[i], 0, sizeof m[i]);
        snprintf(m[i].mount, sizeof m[i].mount, "%s", f[i].mnt);
        snprintf(m[i].dev, sizeof m[i].dev, "%s", f[i].dev);
        snprintf(m[i].fstype, sizeof m[i].fstype, "%s", f[i].fs);
        m[i].found = 1; m[i].ro = f[i].ro; m[i].size_mb = f[i].size; m[i].free_mb = f[i].free;
    }
}
int platform_log_tail(int which, char lines[][ENG_LOG_COLS], int max) {
    static const char *fake[3] = { "redux: started (desktop build)", "2026-11-16 15:47:40 profile.save - -> schedutil 480000-1512000 ok",
                                   "[    0.000000] Booting Linux (desktop fake)" };
    if (max < 1 || which < 0 || which > 2) return 0;
    snprintf(lines[0], ENG_LOG_COLS, "%s", fake[which]);
    return 1;
}

static char fixed_clock[6];

void platform_set_fixed_clock(const char *hhmm) {
    snprintf(fixed_clock, sizeof fixed_clock, "%s", hhmm ? hhmm : "");
}

void platform_clock(char *buf, int buflen) {
    if (fixed_clock[0]) { snprintf(buf, (size_t)buflen, "%s", fixed_clock); return; }
    time_t t = time(NULL);
    struct tm *tm = localtime(&t);
    snprintf(buf, (size_t)buflen, "%02d:%02d", tm->tm_hour, tm->tm_min);
}
