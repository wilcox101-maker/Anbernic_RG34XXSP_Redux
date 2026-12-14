#include "apps.h"
#include "launcher.h"
#include "pkgs.h"
#ifdef REDUX_PLATFORM_MAINLINE
#include "optapps.h"
#endif
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <dirent.h>
#include <sys/stat.h>

/* Status column: "verified" only where a device result note backs it (the owner, 2026-11-17: update it as
   apps pass on the device). Music: notes/2026-11-13-owner-hw-result-app-center-ports-boot.md and
   #185 check 13. Video: #185 check 9 (plays, no buttons). Ebook (TF1): #185 check 16. Terminal and
   Task Monitor: 11-13 note and #185 check 13. The five Tools: notes/2026-11-13-owner-hw-result-143.md
   (#150). PDF: the stock launch.sh exits without a file argument, so it waits for a file picker. */
typedef struct {
    const char *name, *status;
    const char *dge;              /* .dge app (launch_target LAUNCH_DGE), or NULL */
    const char *bin, *env, *args; /* or a program run from its own folder (launcher_start_app) */
} app_t;
/* Terminal programs run in Redux Terminal (frontend/term; the owner 2026-11-17 A, PR 3 of 3: the apps
   moved over from the stock SimpleTerminal, which Redux no longer starts). main writes it to /tmp
   at start (term.c); it takes -e <command> and --hold (wait for a button after the command ends),
   and MENU quits. Task Monitor runs htop (/usr/bin/htop, Ubuntu package htop; the owner installed it
   with apt, decision 2026-11-13 is htop for all: Settings > System > Packages supplies it). */
#define TERM_BIN "/tmp/redux-term"
static const app_t apps[APP_COUNT] = {
    [APP_MUSIC]     = { "Music Player", "verified", "/mnt/vendor/bin/music/ap.dge" },
    [APP_VIDEO]     = { "Video Player", "plays; no buttons", "/mnt/vendor/bin/video/vp.dge" },
    [APP_EBOOK_TF1] = { "Ebook Reader", "verified", "/mnt/vendor/bin/ebook/reader_mmc.dge" },
    [APP_EBOOK_TF2] = { "Ebook Reader", "not verified", "/mnt/vendor/bin/ebook/reader_sdcard.dge" },
    /* File Manager is Midnight Commander (the owner 2026-11-17: replaces the stock dinguxCommander; mc
       installed with apt, works, shows Chinese file names). Statuses below are "verified" only once
       a device result backs the Redux Terminal launch (they were verified in SimpleTerminal). */
    [APP_FILES]     = { "File Manager", "not verified", NULL, TERM_BIN, "HOME=/root", "-e mc" },
    [APP_PDF]       = { "PDF Reader", "later (needs a file picker)", NULL },
    [APP_TERMINAL]  = { "Terminal", "not verified", NULL, TERM_BIN, "HOME=/root", NULL },
    [APP_TOP]       = { "Task Monitor (htop)", "not verified", NULL, TERM_BIN, "HOME=/root", "-e htop" },
    /* Tools: stock Ubuntu programs, each seen present with no missing libraries on the owner's unit
       (2026-11-13 check). The default ALSA card is the one Redux's volume (amixer) already uses.
       evtest reads the buttons device without grabbing it, so MENU still quits the terminal. */
    [APP_MIXER]        = { "Audio Mixer", "not verified", NULL, TERM_BIN, "HOME=/root", "-e alsamixer" },
    [APP_NETWORK]      = { "Network Setup", "not verified", NULL, TERM_BIN, "HOME=/root", "-e nmtui" },
    [APP_BLUETOOTH]    = { "Bluetooth", "not verified", NULL, TERM_BIN, "HOME=/root", "-e bluetoothctl" },
    [APP_INPUT_TEST]   = { "Input Test", "not verified", NULL, TERM_BIN, "HOME=/root", "-e evtest /dev/input/event1" },
    [APP_SPEAKER_TEST] = { "Speaker Test", "not verified", NULL, TERM_BIN, "HOME=/root", "--hold -e speaker-test -t wav -c 2 -l 1" },
    /* --off: no logo, so the text fits the terminal width (the owner 12:56: the logo ran off the right).
       --hold keeps it on screen until a button. */
    [APP_NEOFETCH]     = { "NeoFetch", "not verified", NULL, TERM_BIN, "HOME=/root", "--hold -e neofetch --off" },
    [APP_OWNER]        = { "Owner Access", "not verified", NULL },   /* ReduxOS tool only (mainline_tool) */
};

/* Item Help text (wrapped by the UI) and the card each one reads from (the [TF1]/[TF2] tag). The two
   Ebook Readers are one stock reader per card, so the tag is what tells them apart. */
static const struct { const char *help, *where; int card; } info[APP_COUNT] = {
    [APP_MUSIC]     = { "Plays music from the cards.", NULL, 0 },
    [APP_VIDEO]     = { "Plays videos from the cards. Its buttons don't work yet.", NULL, 0 },
    [APP_EBOOK_TF1] = { "Reads books on the TF1 card (the Roms partition). M quits back to Redux.", NULL, 1 },
    [APP_EBOOK_TF2] = { "Reads books on the TF2 card (the second card). M quits back to Redux.", NULL, 2 },
    [APP_FILES]     = { "Midnight Commander, in Redux Terminal. Browse and copy files.", "mc", 0 },
    [APP_PDF]       = { "Opens PDF files. Waits for a file picker, so it can't start yet.", NULL, 0 },
    [APP_TERMINAL]  = { "A command line on the device, in Redux Terminal. M quits back to Redux.", NULL, 0 },
    [APP_TOP]       = { "Shows running programs, CPU and memory (htop).", "htop", 0 },
    [APP_MIXER]     = { "Sets audio levels (alsamixer).", "alsamixer", 0 },
    [APP_NETWORK]   = { "Sets up Wi-Fi and network (nmtui).", "nmtui", 0 },
    [APP_BLUETOOTH] = { "Pairs Bluetooth devices (bluetoothctl).", "bluetoothctl", 0 },
    [APP_INPUT_TEST]   = { "Shows every button press (evtest).", "evtest", 0 },
    [APP_SPEAKER_TEST] = { "Plays a test sound on the left and right speakers.", "speaker-test", 0 },
    [APP_NEOFETCH]  = { "Shows the system at a glance: OS, kernel, CPU and memory. Any button returns.", "neofetch", 0 },
    [APP_OWNER]     = { "Sets your owner password for sudo: full control of the system, including the power to break it.", "sudo", 0 },
};

static const char *root = "";
static int n_order = -1;   /* rows built (build_order); -1 = rebuild */

/* Card apps (ReduxOS): top-level *.sh and *.desktop files in the games card's APPS folder. Read only:
   a readdir, nothing on the card is created, changed or deleted. */
#ifdef REDUX_PLATFORM_MAINLINE
static const char *card_dir = "/roms/APPS";
static int card_no = 2;
#else
static const char *card_dir;
static int card_no;
#endif
static struct { char name[64], file[128]; } card_apps[APPS_CARD_MAX];
static int n_card;
static char card_path[512];

void apps_set_card_dir(const char *dir, int card) { card_dir = dir; card_no = card; n_order = -1; }

static int card_row(int id) { return id >= APPS_CARD_BASE && id < APPS_CARD_BASE + n_card ? id - APPS_CARD_BASE : -1; }

static void card_scan(void) {
    n_card = 0;
    if (!card_dir || !card_dir[0]) return;
    DIR *d = opendir(card_dir);
    if (!d) return;
    struct dirent *de;
    while (n_card < APPS_CARD_MAX && (de = readdir(d)) != NULL) {
        const char *n = de->d_name, *dot = strrchr(n, '.');
        if (n[0] == '.' || !dot || (strcasecmp(dot, ".sh") != 0 && strcasecmp(dot, ".desktop") != 0)) continue;
        if (strlen(n) >= sizeof card_apps[0].file || strchr(n, '\t') || strchr(n, '\n')) continue;
        char path[512];
        struct stat st;
        snprintf(path, sizeof path, "%s/%s", card_dir, n);
        if (stat(path, &st) != 0 || !S_ISREG(st.st_mode)) continue;
        snprintf(card_apps[n_card].file, sizeof card_apps[0].file, "%.127s", n);
        int len = (int)(dot - n);
        if (len >= (int)sizeof card_apps[0].name) len = (int)sizeof card_apps[0].name - 1;
        snprintf(card_apps[n_card].name, sizeof card_apps[0].name, "%.*s", len, n);
        for (char *c = card_apps[n_card].name; *c; c++) if (*c == '_') *c = ' ';
        n_card++;
    }
    closedir(d);
}

/* Rows of the Apps list. File Manager, Music Player and Video Player are left out: they are on Main
   (the owner, 2026-11-13 12d: A; 2026-11-17: Music and Video too). Audio Mixer and Speaker Test live in
   Settings > Audio; Task Monitor, Bluetooth, Input Test and Network Setup in Settings (the owner,
   2026-11-17 11:49). Rows are sorted by name (the owner, 2026-11-17). */
static int listed(int i) {
    switch (i) {
    case APP_FILES: case APP_MUSIC: case APP_VIDEO:
    case APP_MIXER: case APP_SPEAKER_TEST:
    case APP_TOP: case APP_BLUETOOTH: case APP_INPUT_TEST: case APP_NETWORK:
    case APP_OWNER:
        return 0;
    default:
        return 1;
    }
}

/* Rows: the hand-written apps above plus every catalog package (tools/extras.ini) that has an
   `app =` name and a `launch =` line and whose binary is installed (the owner 2026-11-17 A). Those get
   ids APP_COUNT + catalog index. The list is rebuilt when Apps opens (apps_rescan). */
static int order[APPS_MAX_ROWS];

static int catalog_installed(int k) {
    static const char *dirs[] = { "/usr/bin", "/usr/local/bin", "/bin", "/usr/games" };
    const char *bin = pkgs_binary(k);
    if (!bin[0]) return 0;
    char path[512];
    struct stat st;
    for (size_t d = 0; d < sizeof dirs / sizeof dirs[0]; d++) {
        snprintf(path, sizeof path, "%s%s/%s", root, dirs[d], bin);
        if (stat(path, &st) == 0 && S_ISREG(st.st_mode)) return 1;
    }
    return 0;
}

static int catalog_row(int id) { return id >= APP_COUNT && id < APP_COUNT + pkgs_count() ? id - APP_COUNT : -1; }

/* Optional packages (ReduxOS, S4/REDUXDS-PKG): ids APPS_OPT_BASE + row of optional-apps.tsv. */
#ifdef REDUX_PLATFORM_MAINLINE
static int opt_row(int id) { return id >= APPS_OPT_BASE && id < APPS_OPT_BASE + optapps_count() ? id - APPS_OPT_BASE : -1; }
#else
static int opt_row(int id) { (void)id; return -1; }
#endif

static const char *name_of(int id) {
    int k = catalog_row(id);
    if (card_row(id) >= 0) return card_apps[card_row(id)].name;
#ifdef REDUX_PLATFORM_MAINLINE
    int o = opt_row(id);
    if (o >= 0) return optapps_name(o);
#endif
    return k >= 0 ? pkgs_app(k) : (id >= 0 && id < APP_COUNT) ? apps[id].name : "";
}

void apps_rescan(void) { n_order = -1; }

static void build_order(void) {
    if (n_order >= 0) return;
    n_order = 0;
    for (int i = 0; i < APP_COUNT; i++) if (listed(i)) order[n_order++] = i;
    for (int k = 0; k < pkgs_count() && n_order < APPS_MAX_ROWS; k++)
        if (pkgs_app(k)[0] && pkgs_launch(k)[0] && catalog_installed(k)) order[n_order++] = APP_COUNT + k;
#ifdef REDUX_PLATFORM_MAINLINE
    int n_opt = optapps_rescan();
    for (int o = 0; o < n_opt && n_order < APPS_MAX_ROWS; o++) order[n_order++] = APPS_OPT_BASE + o;
#endif
    card_scan();
    for (int c = 0; c < n_card && n_order < APPS_MAX_ROWS; c++) order[n_order++] = APPS_CARD_BASE + c;
    for (int a = 1; a < n_order; a++)          /* insertion sort, case-insensitive by name */
        for (int b = a; b > 0 && strcasecmp(name_of(order[b - 1]), name_of(order[b])) > 0; b--) {
            int t = order[b]; order[b] = order[b - 1]; order[b - 1] = t;
        }
}

int apps_count(void) {
    build_order();
    return n_order;
}

int apps_list_id(int row) {
    build_order();
    return (row >= 0 && row < n_order) ? order[row] : -1;
}

int apps_row_of(int id) {
    build_order();
    for (int r = 0; r < n_order; r++) if (order[r] == id) return r;
    return -1;
}

const char *apps_name(int i) { return name_of(i); }

const char *apps_status(int i) {
#ifdef REDUX_PLATFORM_MAINLINE
    static char st[64];
    if (opt_row(i) >= 0) { optapps_status(opt_row(i), st, (int)sizeof st); return st; }
#endif
    if (catalog_row(i) >= 0) return "from Packages";
    if (card_row(i) >= 0) return "on the card";
    return (i >= 0 && i < APP_COUNT) ? apps[i].status : "";
}

const char *apps_help(int i) {
    int k = catalog_row(i);
    if (card_row(i) >= 0) return "A script from the card's APPS folder. It runs when you pick it, and Redux comes back when it exits.";
    if (opt_row(i) >= 0) return "An optional package. A asks for the install; once it is installed, A starts it.";
    if (k >= 0) return pkgs_desc(k)[0] ? pkgs_desc(k) : "Installed from Packages. Runs in Redux Terminal.";
    return (i >= 0 && i < APP_COUNT && info[i].help) ? info[i].help : "";
}

int apps_card(int i) {
    if (card_row(i) >= 0) return card_no;
    return (i >= 0 && i < APP_COUNT) ? info[i].card : 0;
}

const char *apps_where(int i) {
    int c = card_row(i), k = catalog_row(i);
    if (c >= 0) { snprintf(card_path, sizeof card_path, "Roms/APPS/%s", card_apps[c].file); return card_path; }
    if (k >= 0) return pkgs_binary(k);
    if (i < 0 || i >= APP_COUNT) return "";
    if (info[i].where) return info[i].where;
    return apps[i].dge ? apps[i].dge : apps[i].bin ? apps[i].bin : "";
}

int apps_card_count(void) { build_order(); return n_card; }

/* ReduxOS: the terminal tools in Settings run as root-owned scripts in /usr/share/reduxos/tools (ReduxOS
   image), through redux-run APPS -> redux-launch -> redux-kbapp (OSK terminal), as the player. Stock's
   /tmp/redux-term does not exist there. Network Setup (iwctl) and Bluetooth (bluetoothctl) work because the
   image puts the player in groups netdev and bluetooth (iwd/bluez D-Bus policy; the owner, 2026-12-14). */
#ifdef REDUX_PLATFORM_MAINLINE
#define REDUXOS_TOOLS "/usr/share/reduxos/tools"
static const char *mainline_tool(int i) {
    switch (i) {
    case APP_TOP:          return REDUXOS_TOOLS "/Task Monitor.sh";
    case APP_INPUT_TEST:   return REDUXOS_TOOLS "/Input Test.sh";
    case APP_MIXER:        return REDUXOS_TOOLS "/Audio Mixer.sh";
    case APP_SPEAKER_TEST: return REDUXOS_TOOLS "/Speaker Test.sh";
    case APP_NETWORK:      return REDUXOS_TOOLS "/Network Setup.sh";
    case APP_BLUETOOTH:    return REDUXOS_TOOLS "/Bluetooth.sh";
    case APP_TERMINAL:     return REDUXOS_TOOLS "/Terminal.sh";
    case APP_FILES:        return REDUXOS_TOOLS "/File Manager.sh";
    case APP_NEOFETCH:     return REDUXOS_TOOLS "/NeoFetch.sh";
    case APP_OWNER:        return REDUXOS_TOOLS "/Owner Access.sh";
    default:               return NULL;
    }
}
#endif

int apps_launchable(int i) {
#ifdef REDUX_PLATFORM_MAINLINE
    if (i >= 0 && i < APP_COUNT && mainline_tool(i)) return 1;   /* a missing script says so on launch */
#endif
    if (catalog_row(i) >= 0 || opt_row(i) >= 0 || card_row(i) >= 0) return 1;
    return i >= 0 && i < APP_COUNT && (apps[i].dge != NULL || apps[i].bin != NULL);
}

void apps_set_root(const char *r) { root = r ? r : ""; n_order = -1; }

int apps_launch(int i) {
    if (!apps_launchable(i)) return -1;
#ifdef REDUX_PLATFORM_MAINLINE
    if (opt_row(i) >= 0) {
        int rc = optapps_activate(opt_row(i));
        return rc == OPTA_RC_REQUESTED ? APPS_INSTALL_REQUESTED : rc == OPTA_RC_BUSY ? APPS_INSTALL_BUSY
             : rc == OPTA_RC_INSTALLED ? APPS_INSTALL_DONE : -1;
    }
#endif
    char path[512];
    struct stat st;
#ifdef REDUX_PLATFORM_MAINLINE
    const char *tool = mainline_tool(i);
    if (tool) {
        snprintf(path, sizeof path, "%s%s", root, tool);
        if (stat(path, &st) != 0 || !S_ISREG(st.st_mode)) return -2;
        return launcher_start(LAUNCH_REDUX_RUN, "APPS", tool) == 0 ? 0 : -1;
    }
#endif
    int c = card_row(i);
    if (c >= 0) {
        /* ReduxOS: redux-run's APPS system (redux_exec) runs it as the player, as Game Room does. */
        snprintf(path, sizeof path, "%s/%s", card_dir, card_apps[c].file);
        if (stat(path, &st) != 0 || !S_ISREG(st.st_mode)) return -2;
        return launcher_start(LAUNCH_REDUX_RUN, "APPS", path) == 0 ? 0 : -1;
    }
    int k = catalog_row(i);
    const char *bin = k >= 0 ? TERM_BIN : apps[i].dge ? apps[i].dge : apps[i].bin;
    snprintf(path, sizeof path, "%s%s", root, bin);
    if (stat(path, &st) != 0 || !S_ISREG(st.st_mode)) return -2;
    /* The video player hands playback back through /tmp/.next (launcher_start_video). */
    if (i == APP_VIDEO) return launcher_start_video(apps[i].dge) == 0 ? 0 : -1;
    if (k >= 0) return launcher_start_app(TERM_BIN, "HOME=/root", pkgs_launch(k)) == 0 ? 0 : -1;
    int rc = apps[i].dge ? launcher_start(LAUNCH_DGE, apps[i].dge, NULL)
                         : launcher_start_app(apps[i].bin, apps[i].env, apps[i].args);
    return rc == 0 ? 0 : -1;
}
