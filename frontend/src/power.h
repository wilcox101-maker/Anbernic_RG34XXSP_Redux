#ifndef REDUX_POWER_H
#define REDUX_POWER_H

/* Restart and Power Off. sync first, then reboot or poweroff.
   Desktop builds do not run the commands unless a test hook is set.
   Never writes to /mnt/mmc. */

#ifdef REDUX_PLATFORM_MAINLINE
/* ReduxOS: the menu runs as the unprivileged player and the image has no polkitd, so logind would
   refuse PowerOff/Reboot from it (systemd src/shared/bus-polkit.c denies non-root callers when polkit
   is absent). Same pattern as the games-card repair (R39): the player creates a request file in
   /run/reduxos/request (root:player 0770) and a root .path unit in the image acts on it. */
#define POWER_REBOOT_CMD   "sync && touch /run/reduxos/request/reboot"
#define POWER_POWEROFF_CMD "sync && touch /run/reduxos/request/poweroff"
#else
#define POWER_REBOOT_CMD   "sync && reboot"
#define POWER_POWEROFF_CMD "sync && poweroff"
#endif

typedef int (*power_run_fn)(const char *command);

/* Tests replace the exec. NULL restores the real path (stock and mainline builds only). */
void power_set_run(power_run_fn fn);

/* 0 if the command was started. -1 otherwise.
   Desktop builds return -1 unless a test hook is set. They do not reboot. */
int power_reboot(void);
int power_poweroff(void);

/* The command the last call asked to run, or "" if none. For tests. */
const char *power_last_command(void);

#endif
