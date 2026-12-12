#ifndef REDUX_ROMSCAN_H
#define REDUX_ROMSCAN_H

/* Read-only scan of the ROM roots (stock: TF1 /mnt/mmc/Roms and TF2 /mnt/sdcard/Roms). Never creates, edits or
   deletes anything under that root. Desktop builds with no REDUX_ROMS set a
   zero-byte fixture under /tmp so the F0 ROM mock-up still matches. */

/* ROM roots on the device: TF1 (Roms partition) and TF2 (second card, if inserted).
   Both are read only. A missing card or folder is skipped. */
#define ROMSCAN_TF1 "/mnt/mmc/Roms"
#define ROMSCAN_TF2 "/mnt/sdcard/Roms"
#define ROMSCAN_ROOTS_MAX 4

/* Load one root now. romscan_init picks the root; tests call this directly. */
void romscan_load(const char *root);

/* Load several roots; the same system on two cards becomes one merged, sorted list. */
void romscan_load_roots(const char *const *roots, int nroots);

/* Load REDUX_ROMS (one root or several separated by ':'), else TF1 + TF2 on the
   device, else the desktop fixture. Safe to call again. */
void romscan_init(void);

/* Scan cache in /tmp (RAM): reuse the last scan when no card folder changed (#185).
   romscan_init_cached loads it for the device roots and returns 1, or returns 0 when it is
   missing or stale (call romscan_init then; it scans and saves a fresh cache).
   romscan_load_roots_cached does the same for given roots; scan_if_stale 1 = scan on a miss.
   The cache path is NULL (off) on desktop unless set. */
int romscan_init_cached(void);
int romscan_load_roots_cached(const char *const *roots, int nroots, int scan_if_stale);
void romscan_set_cache_path(const char *path);

/* Tests: free the ROM table, as in a fresh Redux process (every return from a game). */
void romscan_free(void);
/* Tests: how many ROM entries the table can hold now. */
int romscan_rom_capacity(void);

/* Card picker, like stock (the owner 2026-11-16). romscan_card_count: how many of TF1/TF2 hold at least
   one system folder (0 with REDUX_ROMS set). romscan_use_card(0 = TF1, 1 = TF2, scan_if_stale):
   load that card only, from its own cache when fresh; returns 1 = from cache, 0 = scanned (or not
   loaded when scan_if_stale is 0), -1 = no such card. romscan_card: -1 = merged/all, else 0 or 1.
   Desktop has no card roots unless a test sets them. */
int romscan_card_count(void);
int romscan_use_card(int card, int scan_if_stale);
int romscan_card(void);
void romscan_set_card_roots(const char *tf1, const char *tf2);

int romscan_systems(void);
/* Folder key for systems_lookup (may differ from the directory name via an alias). */
const char *romscan_key(int sys);
/* Title used on the ROM screen. GBA is "Game Boy Advance" so the mock-up matches. */
const char *romscan_title(int sys);
int romscan_index_of(const char *key);   /* 0 if missing */

int romscan_roms(int sys);
const char *romscan_rom_name(int sys, int rom);   /* file name without the extension */
const char *romscan_rom_path(int sys, int rom);   /* full path, for launcher_start */
/* RetroArch core for this entry when it has its own (Ports), else NULL. */
const char *romscan_rom_core(int sys, int rom);
/* 1 if the entry is a .sh from the card (Roms/PORTS). */
int romscan_rom_is_script(int sys, int rom);

/* How many rows a list draws before it scrolls. Shared with the UI. */
#define ROM_LIST_WINDOW 20

#endif
