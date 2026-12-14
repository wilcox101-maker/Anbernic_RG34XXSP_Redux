#ifndef REDUX_REMAP_MAINLINE_H
#define REDUX_REMAP_MAINLINE_H

#include "remap.h"

/* Input map for ReduxOS (mainline kernel), from the H700 research R21 map (rows I1-I6).
   Desk only: codes come from the upstream RG35XX-2024 device tree plus our L3/R3 patch; none of it
   has run on an RG34XX-SP yet (K5, K23).

   DANGER (R21 I2): mainline uses the same numbers as stock for different buttons (304/305 swap A/B,
   308 is Y not L1, 310/311 are L1/R1 not Select/Start, 312 is L2 not Menu). Never feed mainline
   events through remap_device_key(). */

/* Input devices by name (R21 I1): probe order is not stable, so open them by EVIOCGNAME. */
#define ML_DEV_BUTTONS  "gpio-keys-gamepad"
#define ML_DEV_VOLUME   "gpio-keys-volume"
#define ML_DEV_LID      "gpio-keys-lid"
#define ML_DEV_STICKS   "adc-joystick"
#define ML_DEV_POWER    "axp20x-pek"
/* ReduxOS merges gpio-keys-gamepad and adc-joystick into one virtual pad (ReduxOS
   image/rootfs/etc/interception/udevmon.yaml + reduxos-gamepad.yaml, interception-tools). udevmon
   grabs both sources (`interception -g`, EVIOCGRAB), so they deliver nothing to other readers; the
   pad carries the same key codes and ABS_X/Y/RX/RY 0..4096. When it exists, it is the buttons AND
   sticks device (bench 10, 2026-12-14: menu drawn, no input, because it read the grabbed sources). */
#define ML_DEV_PAD      "ReduxOS Gamepad"

/* Which of the five devices a name is: 0..4 in the order above, or -1. */
int remap_mainline_device(const char *name);

/* Stick axes on adc-joystick (R21 I4): ABS_X/ABS_Y left, ABS_RX/ABS_RY right. */
#define ML_ABS_LEFT_X   0   /* ABS_X */
#define ML_ABS_LEFT_Y   1   /* ABS_Y */
#define ML_ABS_RIGHT_X  3   /* ABS_RX */
#define ML_ABS_RIGHT_Y  4   /* ABS_RY */

#define ML_KEY_POWER    116   /* KEY_POWER on axp20x-pek */
#define ML_SW_LID       0     /* SW_LID (EV_SW) on gpio-keys-lid */

/* A key code from gpio-keys-gamepad or gpio-keys-volume to a logical button. */
logical_button_t remap_mainline_key(int code);

/* A stick axis value to a direction, relative to the axis's own centre: min and max come from
   EVIOCGABS (raw ADC, about 0..4096). A move past 3/8 of the half-range counts (the stock
   threshold is 1500 of 4096). Unknown axis or inside the dead zone: LB_NONE. */
logical_button_t remap_mainline_axis(int code, int value, int min, int max);

#endif
