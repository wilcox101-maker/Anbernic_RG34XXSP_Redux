#ifndef REDUX_APPS_H
#define REDUX_APPS_H

/* App Center (decisions 2026-11-13: local launcher, menu option A).
   Read only: lists and launches apps already on the device. Never installs,
   downloads, copies or deletes. Paths from notes/2026-11-13-claude-message-stock-apps.md. */

typedef enum {
    APP_MUSIC, APP_VIDEO, APP_EBOOK_TF1, APP_EBOOK_TF2, APP_FILES, APP_PDF, APP_TERMINAL, APP_TOP,
    /* Tools (Core Apps decision A, 2026-11-13): stock terminal programs, in Redux Terminal. */
    APP_MIXER, APP_NETWORK, APP_BLUETOOTH, APP_INPUT_TEST, APP_SPEAKER_TEST,
    APP_NEOFETCH,   /* the owner 2026-11-17: installed with apt, works */
    APP_OWNER,      /* ReduxOS only: Settings > Owner Access (sets the owner's sudo password; the owner 2026-12-14) */
    APP_COUNT
} app_id_t;

#include "optpkg.h"
#include "pkgs.h"

/* Most rows the Apps list can have: hand-written apps, installed catalog packages, and (mainline)
   optional packages from optional-apps.tsv. Ids from APPS_OPT_BASE up are optional packages. */
#define APPS_OPT_BASE (APP_COUNT + PKGS_MAX)
/* Card apps (ReduxOS): scripts in the games card's APPS folder, ids from APPS_CARD_BASE up. */
#define APPS_CARD_BASE (APPS_OPT_BASE + OPTPKG_MAX)
#define APPS_CARD_MAX  32
#define APPS_MAX_ROWS (APPS_CARD_BASE + APPS_CARD_MAX)

/* apps_launch results besides 0 / -1 / -2, for optional packages (mainline only). */
#define APPS_INSTALL_REQUESTED  1
#define APPS_INSTALL_BUSY      -3
#define APPS_INSTALL_DONE      -4

/* Rows in the Apps list (File Manager is on Main only), the app id on a row, and the row of an
   app id (-1 if not listed). Ids from APP_COUNT up are catalog packages (tools/extras.ini `app =`
   and `launch =`) that are installed; apps_rescan() rebuilds the list (call when Apps opens). */
void apps_rescan(void);
int apps_count(void);
int apps_list_id(int row);
int apps_row_of(int id);
/* App name, and its status column ("not verified", "later ..."). */
const char *apps_name(int i);
const char *apps_status(int i);
/* Item Help pane (Setup Utility look, ReduxOS assets/brand/ui/menu-appcenter.png): what the app
   does, and where it lives. apps_card: 0 = on the device, 1 = TF1, 2 = TF2 (the [TF1]/[TF2] tag).
   apps_where: the path shown in the pane ("" = none). */
const char *apps_help(int i);
int apps_card(int i);
const char *apps_where(int i);
/* Rows from the card's APPS folder in the current list. */
int apps_card_count(void);

/* Card apps folder and its card (1 = TF1, 2 = TF2); NULL turns card apps off. Mainline default:
   /roms/APPS on TF2 (ReduxOS docs/games-card.md), launched through `redux-run APPS <path>` like
   Game Room's Apps system. Other builds: off (Redux CFW runs only Roms/PORTS scripts, AGENTS.md). */
void apps_set_card_dir(const char *dir, int card);

/* 1 if the row can be launched now (has a binary path). */
int apps_launchable(int i);

/* Tests only: prefix put in front of each path for the "is it installed" check. */
void apps_set_root(const char *root);

/* Write /tmp/.next for app i. 0 = ok (main should exit), -1 = not launchable,
   -2 = the binary is not on this device. On an optional-package row (ReduxOS) it asks for the
   install instead: APPS_INSTALL_REQUESTED, _BUSY (already asked or installing) or _DONE. */
int apps_launch(int i);

#endif
