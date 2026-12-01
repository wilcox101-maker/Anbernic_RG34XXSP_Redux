#ifndef REDUX_PLATFORM_MAINLINE_H
#define REDUX_PLATFORM_MAINLINE_H

#include <stddef.h>

/* Extras of the mainline platform (platform_mainline.c), for tests and the later port. */

/* Read sysfs under this prefix (tests point it at a fixture tree). NULL or "" = the real /. */
void platform_mainline_set_root(const char *root);

/* The power_supply folder whose type is Battery, as "/sys/class/power_supply/<name>". 0 found. */
int platform_mainline_battery_dir(char *out, size_t n);

/* Index of the thermal zone with this type (e.g. "cpu-thermal"), or -1. */
int platform_mainline_zone(const char *type);

#endif
