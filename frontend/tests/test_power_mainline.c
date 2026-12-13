/* ReduxOS (mainline) Restart / Power Off: request files for the image's root .path units, never a
   direct reboot/poweroff from the unprivileged menu. No device. Exit 0 = pass. */
#include <stdio.h>
#include <string.h>
#include "power.h"

static int fails;
static void expect(int ok, const char *what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what); if (!ok) fails++; }
static char got[64];
static int hook(const char *cmd) { snprintf(got, sizeof got, "%s", cmd); return 0; }

int main(void) {
    power_set_run(hook);
    expect(power_reboot() == 0, "reboot request started");
    expect(strcmp(got, "sync && touch /run/reduxos/request/reboot") == 0, "Restart = reboot request file");
    expect(power_poweroff() == 0, "poweroff request started");
    expect(strcmp(got, "sync && touch /run/reduxos/request/poweroff") == 0, "Power Off = poweroff request file");
    expect(strstr(POWER_REBOOT_CMD, "sudo") == NULL && strstr(POWER_POWEROFF_CMD, "sudo") == NULL, "no sudo");
    return fails ? 1 : 0;
}
