/* See remap_mainline.h. Codes: R21 map rows I2 (buttons), I3 (D-pad), I4 (sticks), I5 (volume). */
#include "remap_mainline.h"
#include <string.h>

int remap_mainline_device(const char *name) {
    static const char *const names[] = { ML_DEV_BUTTONS, ML_DEV_VOLUME, ML_DEV_LID, ML_DEV_STICKS, ML_DEV_POWER };
    if (!name) return -1;
    for (int i = 0; i < (int)(sizeof names / sizeof names[0]); i++)
        if (strcmp(name, names[i]) == 0) return i;
    return -1;
}

logical_button_t remap_mainline_key(int code) {
    switch (code) {
    case 0x130: return LB_B;        /* BTN_SOUTH 304 = B */
    case 0x131: return LB_A;        /* BTN_EAST 305 = A */
    case 0x133: return LB_X;        /* BTN_NORTH 307 = X */
    case 0x134: return LB_Y;        /* BTN_WEST 308 = Y */
    case 0x136: return LB_L1;       /* BTN_TL 310 */
    case 0x137: return LB_R1;       /* BTN_TR 311 */
    case 0x138: return LB_L2;       /* BTN_TL2 312 */
    case 0x139: return LB_R2;       /* BTN_TR2 313 */
    case 0x13a: return LB_SELECT;   /* BTN_SELECT 314 */
    case 0x13b: return LB_START;    /* BTN_START 315 */
    case 0x13c: return LB_MENU;     /* BTN_MODE 316 */
    case 0x13d: return LB_L3;       /* BTN_THUMBL 317 (patch 0006, PE8) */
    case 0x13e: return LB_R3;       /* BTN_THUMBR 318 (patch 0006, PE9) */
    case 0x220: return LB_UP;       /* BTN_DPAD_UP: the D-pad is keys on mainline (I3) */
    case 0x221: return LB_DOWN;     /* BTN_DPAD_DOWN */
    case 0x222: return LB_LEFT;     /* BTN_DPAD_LEFT */
    case 0x223: return LB_RIGHT;    /* BTN_DPAD_RIGHT */
    case 115:   return LB_VOL_UP;   /* KEY_VOLUMEUP on gpio-keys-volume (I5) */
    case 114:   return LB_VOL_DOWN; /* KEY_VOLUMEDOWN */
    default:    return LB_NONE;
    }
}

logical_button_t remap_mainline_axis(int code, int value, int min, int max) {
    if (max <= min) return LB_NONE;
    long centre = ((long)min + (long)max) / 2;
    long thr = ((long)max - (long)min) * 3 / 16;   /* 3/8 of the half-range */
    long d = (long)value - centre;
    int horizontal = code == ML_ABS_LEFT_X || code == ML_ABS_RIGHT_X;
    int vertical = code == ML_ABS_LEFT_Y || code == ML_ABS_RIGHT_Y;
    if (!horizontal && !vertical) return LB_NONE;
    /* Sign: the X axes are inverted by the DT's abs-range so that larger = right, like stock; the
       real order and sign are device check K5. */
    if (d < -thr) return horizontal ? LB_LEFT : LB_UP;
    if (d > thr)  return horizontal ? LB_RIGHT : LB_DOWN;
    return LB_NONE;
}
