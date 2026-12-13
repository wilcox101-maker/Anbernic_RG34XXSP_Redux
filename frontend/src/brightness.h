#ifndef REDUX_BRIGHTNESS_H
#define REDUX_BRIGHTNESS_H

/* Persistent display brightness.
   The backlight is set with the sunxi display driver: ioctl(/dev/disp, DISP_LCD_SET_BRIGHTNESS
   0x102, {screen 0, value 0-255}). Device-checked by the owner 2026-11-13: 40 dims, 200 brightens.
   The AXP2202 attribute /sys/class/power_supply/axp2202-battery/brightness only stores 0-100 and
   the kernel never applies it (Ghidra 2026-11-14, docs/kernel-research); Redux still writes the level there too,
   in case a stock script reads it. Levels 1-20, never 0.
   Min, max and default live here so a later builder can widen the range once
   the real upper limit is known. Do not probe above BRIGHTNESS_MAX.
   Saved to /mnt/data/redux/brightness on the device, /tmp/redux.brightness on desktop.
   Desktop builds do not write sysfs unless a test hook is set. */

#define BRIGHTNESS_MIN     1
#define BRIGHTNESS_MAX     20
#define BRIGHTNESS_DEFAULT 5

typedef int (*brightness_write_fn)(int level);

/* Tests replace the sysfs write. NULL restores the real path (stock builds only). */
void brightness_set_write(brightness_write_fn fn);

/* Tests point at a temp file. NULL restores the build default. */
void brightness_set_path(const char *path);

/* Current level, BRIGHTNESS_MIN..BRIGHTNESS_MAX. Default BRIGHTNESS_DEFAULT until loaded. */
int brightness_get(void);

/* Step by dir (+1 or -1), clamp, apply, save. Returns the new level. */
/* Re-read the saved level (no hardware write): another tool may have changed it. */
void brightness_reread(void);
int brightness_step(int dir);

/* Load the saved level if the file exists, then apply it. */
void brightness_load(void);

/* Re-apply the current level (startup). */
int brightness_apply(void);

/* Reset All: forget the saved level, go back to BRIGHTNESS_DEFAULT and apply it. */
void brightness_reset(void);

/* Backlight value 0-255 for a level: 16 at level 1 (never dark), 255 at level 20. */
int brightness_disp_value(int level);

/* Menu idle dimming (F4 step 3, notes/2026-11-10-owner-decision-power-management.md): after
   BRIGHTNESS_DIM_AFTER_MS without input the backlight drops to BRIGHTNESS_DIM_PERCENT of the
   current level (never below BRIGHTNESS_MIN); any button restores it. Nothing is saved. */
#define BRIGHTNESS_DIM_AFTER_MS 60000u
#define BRIGHTNESS_DIM_PERCENT  30

/* on = 1 dims (once), on = 0 restores the saved level. brightness_step/apply also undim. */
void brightness_dim(int on);
int  brightness_dimmed(void);
int  brightness_dim_level(int level);

/* The level the last apply asked to write, or -1. For tests. */
int brightness_last_written(void);

#endif
