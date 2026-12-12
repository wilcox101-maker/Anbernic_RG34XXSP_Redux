#define _POSIX_C_SOURCE 200809L
#include "systems.h"
#include "launcher.h"
#include <string.h>

/* Paths confirmed on device 2026-11-10. 2026-11-11: the .dge launch failed on
   the device for SMS, PCE, SFC and WS (exit to the stock "Exit Game" screen),
   so those systems use RetroArch cores that are installed in
   /mnt/vendor/deep/retro/cores. PS and NEOGEO are the stock folder names. */
static const system_entry_t systems[] = {
    { "GBA",  LAUNCH_RETROARCH, "mgba_libretro.so" },
    { "GB",   LAUNCH_RETROARCH, "gambatte_libretro.so" },
    { "GBC",  LAUNCH_RETROARCH, "gambatte_libretro.so" },
    { "NES",  LAUNCH_RETROARCH, "fceumm_libretro.so" },
    { "SNES", LAUNCH_RETROARCH, "snes9x_libretro.so" },
    { "MD",   LAUNCH_RETROARCH, "genesis_plus_gx_libretro.so" },
    { "PS1",  LAUNCH_RETROARCH, "pcsx_rearmed_libretro.so" },
    { "NEOGEO", LAUNCH_RETROARCH, "fbneo_libretro.so" },
    { "FBNEO", LAUNCH_RETROARCH, "fbneo_libretro.so" },
    { "CPS1", LAUNCH_RETROARCH, "fbalpha2012_cps1_libretro.so" },
    { "CPS2", LAUNCH_RETROARCH, "fbalpha2012_cps2_libretro.so" },
    { "CPS3", LAUNCH_RETROARCH, "fbalpha2012_cps3_libretro.so" },
    /* MAME: stock has a MAME folder and xmame.dge, but .dge launches fail, so use the
       stock mame2003_plus core (listed on the device 2026-11-12). It wants 0.78-era romsets. */
    { "MAME", LAUNCH_RETROARCH, "mame2003_plus_libretro.so" },
    /* Folders on the owner's card, cores from the device's core list (2026-11-12). Empty
       folders are skipped by the scanner, so mapping them costs nothing. */
    { "A2600",      LAUNCH_RETROARCH, "stella2014_libretro.so" },
    { "A5200",      LAUNCH_RETROARCH, "a5200_libretro.so" },
    { "A7800",      LAUNCH_RETROARCH, "prosystem_libretro.so" },
    { "A800",       LAUNCH_RETROARCH, "atari800_libretro.so" },
    { "LYNX",       LAUNCH_RETROARCH, "handy_libretro.so" },
    { "ATARIST",    LAUNCH_RETROARCH, "hatari_libretro.so" },
    { "AMIGA",      LAUNCH_RETROARCH, "puae_libretro.so" },
    { "C64",        LAUNCH_RETROARCH, "vice_x64_libretro.so" },
    { "VIC20",      LAUNCH_RETROARCH, "vice_xvic_libretro.so" },
    { "MSX",        LAUNCH_RETROARCH, "bluemsx_libretro.so" },
    { "DOS",        LAUNCH_RETROARCH, "dosbox_pure_libretro.so" },
    { "SCUMMVM",    LAUNCH_RETROARCH, "scummvm_libretro.so" },
    { "EASYRPG",    LAUNCH_RETROARCH, "easyrpg_libretro.so" },
    { "ONS",        LAUNCH_RETROARCH, "onscripter_libretro.so" },
    { "FDS",        LAUNCH_RETROARCH, "fceumm_libretro.so" },
    { "GW",         LAUNCH_RETROARCH, "gw_libretro.so" },
    { "POKE",       LAUNCH_RETROARCH, "pokemini_libretro.so" },
    { "VB",         LAUNCH_RETROARCH, "mednafen_vb_libretro.so" },
    { "PICO",       LAUNCH_RETROARCH, "fake08_libretro.so" },
    { "SEGA32X",    LAUNCH_RETROARCH, "picodrive_libretro.so" },
    { "MDCD",       LAUNCH_RETROARCH, "genesis_plus_gx_libretro.so" },
    { "SATURN",     LAUNCH_RETROARCH, "yabasanshiro_libretro.so" },
    { "N64",        LAUNCH_RETROARCH, "mupen64plus_next_libretro.so" },
    { "DREAMCAST",  LAUNCH_RETROARCH, "flycast_libretro.so" },
    { "NAOMI",      LAUNCH_RETROARCH, "flycast_libretro.so" },
    { "ATOMISWAVE", LAUNCH_RETROARCH, "flycast_libretro.so" },
    { "NEOCD",      LAUNCH_RETROARCH, "neocd_libretro.so" },
    { "OPENBOR", LAUNCH_OPENBOR, NULL },   /* .pak games; Core Apps decision A */
    { "PSP",  LAUNCH_PPSSPP,    NULL },
    { "NDS",  LAUNCH_DRASTIC,   NULL },
    { "FC",   LAUNCH_RETROARCH, "fceumm_libretro.so" },
    { "SFC",  LAUNCH_RETROARCH, "snes9x_libretro.so" },
    { "GBA_DGE", LAUNCH_DGE,    "/mnt/vendor/bin/game/gba/gba_emu.dge" },
    { "GBC_DGE", LAUNCH_DGE,    "/mnt/vendor/bin/game/gbc/gbcgb_emu.dge" },
    { "MD_DGE",  LAUNCH_DGE,    "/mnt/vendor/bin/game/md/md_emu.dge" },
    { "SMS",  LAUNCH_RETROARCH, "picodrive_libretro.so" },
    { "GG",   LAUNCH_RETROARCH, "picodrive_libretro.so" },
    { "PCE",  LAUNCH_RETROARCH, "mednafen_pce_fast_libretro.so" },
    { "PCECD", LAUNCH_RETROARCH, "mednafen_pce_fast_libretro.so" },
    { "WS",   LAUNCH_RETROARCH, "mednafen_wswan_libretro.so" },
    { "NGP",  LAUNCH_RETROARCH, "mednafen_ngp_libretro.so" },
    { "PCSX", LAUNCH_PCSX,      NULL },
    /* Ports: each entry carries its own core (ports.c); no system-wide core. */
    { "PORTS", LAUNCH_RETROARCH, NULL },
    { NULL,    0,                NULL }
};

/* Contract table (ReduxOS): filled by systems_load_contract, used instead of `systems` once loaded. */
#define CONTRACT_MAX 128
static char c_name[CONTRACT_MAX][32], c_label[CONTRACT_MAX][64], c_exts[CONTRACT_MAX][96];
static system_entry_t contract[CONTRACT_MAX + 1];
static int use_contract;

int systems_load_contract(FILE *list) {
    if (!list) return -1;
    char line[512];
    int n = 0;
    while (n < CONTRACT_MAX && fgets(line, sizeof line, list)) {
        line[strcspn(line, "\r\n")] = '\0';
        char *f[5] = { line, NULL, NULL, NULL, NULL };
        for (int i = 1; i < 5; i++) {
            char *t = f[i - 1] ? strchr(f[i - 1], '\t') : NULL;
            if (!t) break;
            *t = '\0';
            f[i] = t + 1;
        }
        if (!f[2] || strcmp(f[2], "ready") != 0) continue;
        size_t ln = strlen(f[0]);
        if (ln == 0 || ln >= sizeof c_name[0] || strchr(f[0], '/')) continue;
        memcpy(c_name[n], f[0], ln + 1);
        snprintf(c_label[n], sizeof c_label[n], "%s", f[1]);
        snprintf(c_exts[n], sizeof c_exts[n], "%s", f[4] ? f[4] : "");
        contract[n].name = c_name[n];
        contract[n].target = LAUNCH_REDUX_RUN;
        contract[n].core_or_path = c_name[n];
        n++;
    }
    contract[n].name = NULL;
    use_contract = 1;
    return n;
}

int systems_contract_init(const char *cmd) {
    /* Contract mode even on failure: an empty table offers nothing, never the stock paths. */
    contract[0].name = NULL;
    use_contract = 1;
    FILE *p = popen(cmd ? cmd : "redux-run --list 2>/dev/null", "r");
    if (!p) return -1;
    int n = systems_load_contract(p);
    if (pclose(p) != 0 && n <= 0) return -1;
    return n;
}

const char *systems_label(const char *name) {
    if (!use_contract || !name) return NULL;
    for (int i = 0; contract[i].name; i++)
        if (strcmp(contract[i].name, name) == 0) return c_label[i];
    return NULL;
}

const char *systems_exts(const char *name) {
    if (!use_contract || !name) return NULL;
    for (int i = 0; contract[i].name; i++)
        if (strcmp(contract[i].name, name) == 0) return c_exts[i][0] ? c_exts[i] : NULL;
    return NULL;
}

const system_entry_t *systems_lookup(const char *name) {
    if (use_contract) {
        for (const system_entry_t *s = contract; s->name; s++)
            if (strcmp(s->name, name) == 0) return s;
        return NULL;
    }
    for (const system_entry_t *s = systems; s->name; s++)
        if (strcmp(s->name, name) == 0)
            return s;
    return NULL;
}
