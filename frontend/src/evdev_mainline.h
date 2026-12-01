#ifndef REDUX_EVDEV_MAINLINE_H
#define REDUX_EVDEV_MAINLINE_H

/* ReduxOS (mainline) input reader, roadmap S4 (H700 R21 rows I1-I6). Implements the same
   evdev_reader.h API as the stock reader, so main.c's device loop runs unchanged; the mainline
   build links this file instead of evdev_reader.c. Desk only: nothing here has run on the SP. */

#include "evdev_reader.h"
#include "remap.h"
#include <stddef.h>

enum { ML_ROLE_BUTTONS, ML_ROLE_VOLUME, ML_ROLE_LID, ML_ROLE_STICKS, ML_ROLE_POWER, ML_ROLES };

/* Tests: where event devices live (default /dev/input) and how a device's name is read
   (default: open + EVIOCGNAME). The namer fills buf and returns 0, or returns -1. */
typedef int (*evdev_ml_namer_fn)(const char *path, char *buf, size_t n);
void evdev_ml_set_dir(const char *dir);
void evdev_ml_set_namer(evdev_ml_namer_fn fn);

/* Scan eventN by name (R21 I1: probe order is not stable). paths[role] gets the device path or "".
   Returns how many of the five roles were found. */
int evdev_ml_scan(char paths[ML_ROLES][64]);

/* Stick ranges (R21 I4): raw ADC min/max of each axis, from EVIOCGABS on the device.
   axis 0 left X, 1 left Y, 2 right X, 3 right Y. */
void evdev_ml_set_range(int axis, int min, int max);

/* One input event from a device of this role, as plain logic (tests feed it directly).
   Calls cb(button, pressed) for logical presses and releases. */
void evdev_ml_feed(int role, int type, int code, int value, void (*cb)(logical_button_t, int));

/* Reset stick, lid and power state (also done by evdev_open). */
void evdev_ml_reset(void);

#endif
